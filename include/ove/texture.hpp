#ifndef ove_texture_hpp
#define ove_texture_hpp
#include "Allocator.hpp"

#include <vulkan/vulkan.hpp>

namespace ove
{

struct ImageViewCreateInfo {
	std::optional<vk::ImageViewType> viewType = {};

	vk::ComponentMapping components = {
		vk::ComponentSwizzle::eR,
		vk::ComponentSwizzle::eG,
		vk::ComponentSwizzle::eB,
		vk::ComponentSwizzle::eA
	};

	vk::ImageSubresourceRange subresourceRange = {
		vk::ImageAspectFlagBits::eNone,
		0, VK_REMAINING_MIP_LEVELS,
		0, VK_REMAINING_ARRAY_LAYERS
	};
};

class Texture {
public:
	Texture(void) noexcept {}

	/**
	 * @brief Creates a texture with memory allocated through an ove::Allocator
	 *
	 * @param[in]	allocator					Reference to an ove::Allocator
	 * @param[in]	format						Image format
	 * @param[in]	imageTiling					Image tiling
	 * @param[in]	imageType					Dimensions of image
	 * @param[in]	resolution					Resolution of image
	 * @param[in]	samples						MSAA samples
	 * @param[in]	imageUsage					Image usage flags
	 * @param[in]	memoryProperties			Memory property flags
	 * @param[in]	optionalMemoryProperties	Optional memory property flags
	 * @param[in]	mipLevels					Number of mip levels
	 * @param[in]	layerCount					Array layer count
	 * @param[in]	imageViewCreateInfo			A std::optional ove::ImageViewCreateInfo
	 */
	Texture(
		Allocator &allocator,
		vk::Format format,
		vk::ImageTiling imageTiling,
		vk::ImageType imageType,
		vk::Extent3D resolution,
		vk::SampleCountFlagBits samples,
		vk::ImageUsageFlags imageUsage,
		vk::MemoryPropertyFlags memoryProperties,
		vk::MemoryPropertyFlags optionalMemoryProperties = {},
		uint32_t mipLevels = 1,
		uint32_t layerCount = 1,
		std::optional<ImageViewCreateInfo> imageViewCreateInfo = ImageViewCreateInfo{}
	) {construct(
		&allocator,
		format, imageTiling,
		imageType, resolution, samples,
		imageUsage,
		memoryProperties, optionalMemoryProperties,
		mipLevels, layerCount,
		imageViewCreateInfo
	);}

	/**
	 * @brief Creates a texture with a dedicated allocation
	 *
	 * @param[in]	format						Image format
	 * @param[in]	imageTiling					Image tiling
	 * @param[in]	imageType					Dimensions of image
	 * @param[in]	resolution					Resolution of image
	 * @param[in]	samples						MSAA samples
	 * @param[in]	imageUsage					Image usage flags
	 * @param[in]	memoryProperties			Memory property flags
	 * @param[in]	optionalMemoryProperties	Optional memory property flags
	 * @param[in]	mipLevels					Number of mip levels
	 * @param[in]	layerCount					Array layer count
	 * @param[in]	imageViewCreateInfo			A std::optional ove::ImageViewCreateInfo
	 */
	Texture(
		vk::Format format,
		vk::ImageTiling imageTiling,
		vk::ImageType imageType,
		vk::Extent3D resolution,
		vk::SampleCountFlagBits samples,
		vk::ImageUsageFlags imageUsage,
		vk::MemoryPropertyFlags memoryProperties,
		vk::MemoryPropertyFlags optionalMemoryProperties = {},
		uint32_t mipLevels = 1,
		uint32_t layerCount = 1,
		std::optional<ImageViewCreateInfo> imageViewCreateInfo = ImageViewCreateInfo{}
	) {construct(
		nullptr,
		format, imageTiling,
		imageType, resolution, samples,
		imageUsage,
		memoryProperties, optionalMemoryProperties,
		mipLevels, layerCount,
		imageViewCreateInfo
	);}

	// Destructor
	~Texture() { destroy(); }

	/**
	 * @brief Destructor for manual resource handling 
	 */
	void destroy(void) noexcept;

	// Delete copy operators for RAII
	Texture(const Texture&) = delete;
	Texture& operator=(const Texture&) = delete;

	// Move constructor
	Texture(Texture&& other) noexcept { move(other); }

	// Move assignment
	Texture& operator=(Texture&& other) noexcept;

	/**
	 * @brief Returns a const reference the vk::Buffer
	 */
	const vk::Image &getImage() const noexcept { return image; }

	/**
	 * @brief Returns a const reference the vk::BufferView
	 */
	const vk::ImageView &getView() const noexcept { return view; }

	/**
	 * @brief Explicit bool cast
	 */
	explicit operator bool() const noexcept { return image && allocation.successful(); }

private:
	ove::Allocator *pAllocator = nullptr;
	ove::internal::Allocation allocation = internal::Allocation::createFailedAllocation();
	vk::Image image = VK_NULL_HANDLE;
	vk::ImageView view = VK_NULL_HANDLE;

	void construct(
		Allocator *pAllocator,
		vk::Format format,
		vk::ImageTiling imageTiling,
		vk::ImageType imageType,
		vk::Extent3D resolution,
		vk::SampleCountFlagBits samples,
		vk::ImageUsageFlags imageUsage,
		vk::MemoryPropertyFlags memoryProperties,
		vk::MemoryPropertyFlags optionalMemoryProperties,
		uint32_t mipLevels,
		uint32_t layerCount,

		std::optional<ImageViewCreateInfo> imageViewCreateInfo
	);

	void move(Texture &other) noexcept;
};

class Sampler {
public:
	/**
	 * @brief Creates a texture with a dedicated allocation
	 *
	 * @param[in]	filter					Minimising and maximising filter
	 * @param[in]	mipmapMode				Mipmap mode
	 * @param[in]	maxSamplerAnisotropy	Anisotropy
	 * @param[in]	addressMode				Out of bounds sampling behavior
	 */
	Sampler(
		vk::Filter filter,
		vk::SamplerMipmapMode mipmapMode,
		float maxSamplerAnisotropy = 1.0f,
		vk::SamplerAddressMode addressMode = vk::SamplerAddressMode::eRepeat
	);

	// Destructor
	~Sampler() { destroy(); }

	// Delete copy operators for RAII
	Sampler(const Sampler&) = delete;
	Sampler& operator=(const Sampler&) = delete;

	// Move constructor
	Sampler(Sampler&& other) noexcept { move(other); }

	// Move assignment
	Sampler& operator=(Sampler&& other) noexcept;

	/**
	 * @brief Implicit cast to vk::Sampler
	 */
	operator vk::Sampler() const noexcept { return sampler; }

private:
	vk::Sampler sampler;

	void move(Sampler &other) noexcept;
	void destroy(void) noexcept;
};

}

#endif // ove_texture_hpp