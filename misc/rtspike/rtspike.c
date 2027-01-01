/*
Ray tracing spike: draws one exported CoD map with Vulkan ray queries and a time of day.
Not part of the game. See docs/ray-tracing-spike.md.

    rtspike <scene.rts> [--hour H] [--pos x y z] [--angles pitch yaw] [--baked] [--no-bounce] [--no-bumps]
            [--no-gloss] [--no-occlusion] [--no-parallax]
            [--size W H] [--shot out.ppm] [--samples N]
*/
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_vulkan.h>

#include <jpeglib.h>

#include "rt_sun.h"
#include "rtspike_spv.h"

#define PI 3.14159265f
#define LIGHTMAP_SIZE 512
#define HFOV 80.0f
#define FLAG_BOUNCE 1
#define FLAG_BUMPS 2
#define FLAG_SPECULAR 4
#define FLAG_OCCLUSION 8
#define FLAG_PARALLAX 16
#define WINDOW_SAMPLES 4		// per displayed frame, against grain

static void Die(const char *what) {
	fprintf(stderr, "rtspike: %s\n", what);
	if (!SDL_getenv("RTSPIKE_NO_BOX"))
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "rtspike", what, NULL);
	exit(1);
}

#define VK(call) do { \
		VkResult r_ = (call); \
		if (r_ != VK_SUCCESS) { \
			fprintf(stderr, "%s:%d: Vulkan error %d\n", __FILE__, __LINE__, (int)r_); \
			Die("a Vulkan call failed (see the console)"); \
		} \
	} while (0)

#define GLOBAL_FUNCTIONS(X) \
	X(vkCreateInstance) X(vkEnumerateInstanceLayerProperties)

#define INSTANCE_FUNCTIONS(X) \
	X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceProperties) X(vkGetPhysicalDeviceFeatures2) \
	X(vkGetPhysicalDeviceMemoryProperties) X(vkGetPhysicalDeviceQueueFamilyProperties) \
	X(vkEnumerateDeviceExtensionProperties) X(vkCreateDevice) X(vkGetDeviceProcAddr) X(vkDestroyInstance)

#define SURFACE_FUNCTIONS(X) \
	X(vkGetPhysicalDeviceSurfaceSupportKHR) X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) \
	X(vkGetPhysicalDeviceSurfaceFormatsKHR)

#define DEVICE_FUNCTIONS(X) \
	X(vkGetDeviceQueue) X(vkCreateCommandPool) X(vkAllocateCommandBuffers) X(vkBeginCommandBuffer) \
	X(vkEndCommandBuffer) X(vkResetCommandBuffer) X(vkQueueSubmit) X(vkQueueWaitIdle) X(vkDeviceWaitIdle) \
	X(vkCreateBuffer) X(vkGetBufferMemoryRequirements) X(vkAllocateMemory) X(vkBindBufferMemory) \
	X(vkMapMemory) X(vkUnmapMemory) X(vkDestroyBuffer) X(vkFreeMemory) X(vkGetBufferDeviceAddress) \
	X(vkCreateImage) X(vkGetImageMemoryRequirements) X(vkBindImageMemory) X(vkCreateImageView) \
	X(vkCreateSampler) X(vkCmdPipelineBarrier) X(vkCmdCopyBufferToImage) X(vkCmdCopyImageToBuffer) \
	X(vkCmdBlitImage) X(vkCmdCopyBuffer) X(vkCreateShaderModule) X(vkCreateDescriptorSetLayout) \
	X(vkCreatePipelineLayout) X(vkCreateComputePipelines) X(vkCreateDescriptorPool) \
	X(vkAllocateDescriptorSets) X(vkUpdateDescriptorSets) X(vkCmdBindPipeline) X(vkCmdBindDescriptorSets) \
	X(vkCmdPushConstants) X(vkCmdDispatch) X(vkCreateFence) X(vkWaitForFences) X(vkResetFences) \
	X(vkCreateSemaphore) X(vkCreateAccelerationStructureKHR) X(vkGetAccelerationStructureBuildSizesKHR) \
	X(vkCmdBuildAccelerationStructuresKHR) X(vkGetAccelerationStructureDeviceAddressKHR)

#define SWAPCHAIN_FUNCTIONS(X) \
	X(vkCreateSwapchainKHR) X(vkDestroySwapchainKHR) X(vkGetSwapchainImagesKHR) \
	X(vkAcquireNextImageKHR) X(vkQueuePresentKHR)

#define DECLARE(name) static PFN_##name name;
static PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr;
GLOBAL_FUNCTIONS(DECLARE)
INSTANCE_FUNCTIONS(DECLARE)
SURFACE_FUNCTIONS(DECLARE)
DEVICE_FUNCTIONS(DECLARE)
SWAPCHAIN_FUNCTIONS(DECLARE)

/* ------------------------------------------------------------------ scene file */

typedef struct {
	uint32_t width, height, format, size;
	const unsigned char *data;
} texture_t;

typedef struct {
	uint32_t numVerts, numOpaque, numBlend, numMaterials, numTextures, numLamps, numLightmaps;
	float sun[9], spawn[4];
	const unsigned char *verts, *indices, *triangles, *materials, *lamps, *lightmaps;
	texture_t *textures;
} scene_t;

static const unsigned char *fileData;
static size_t fileSize, filePos;

static const unsigned char *Take(size_t size) {
	const unsigned char *p = fileData + filePos;

	if (size > fileSize - filePos)
		Die("the scene file is cut short");
	filePos += size;
	return p;
}

static void LoadScene(const char *path, scene_t *s) {
	uint32_t i;

	fileData = SDL_LoadFile(path, &fileSize);
	if (!fileData)
		Die("cannot read the scene file");
	if (memcmp(Take(4), "RTS1", 4))
		Die("not a scene file");
	memcpy(&s->numVerts, Take(7 * 4), 7 * 4);
	memcpy(s->sun, Take(sizeof(s->sun)), sizeof(s->sun));
	memcpy(s->spawn, Take(sizeof(s->spawn)), sizeof(s->spawn));
	s->verts = Take((size_t)s->numVerts * 32);
	s->indices = Take((size_t)(s->numOpaque + s->numBlend) * 12);
	s->triangles = Take((size_t)(s->numOpaque + s->numBlend) * 8);
	s->materials = Take((size_t)s->numMaterials * 8);
	s->lamps = Take((size_t)s->numLamps * 32);
	s->lightmaps = Take((size_t)s->numLightmaps * LIGHTMAP_SIZE * LIGHTMAP_SIZE * 3);
	s->textures = calloc(s->numTextures, sizeof(*s->textures));
	for (i = 0; i < s->numTextures; i++) {
		memcpy(&s->textures[i].width, Take(16), 16);
		s->textures[i].data = Take(s->textures[i].size);
	}
}

// The JPEG textures are stored as they are in the game's files
static unsigned char *DecodeJpeg(const unsigned char *data, size_t size, uint32_t *width, uint32_t *height) {
	struct jpeg_decompress_struct info;
	struct jpeg_error_mgr error;
	unsigned char *rgba, *row;
	uint32_t x;

	info.err = jpeg_std_error(&error);
	jpeg_create_decompress(&info);
	jpeg_mem_src(&info, (unsigned char *)data, (unsigned long)size);
	jpeg_read_header(&info, TRUE);
	info.out_color_space = JCS_RGB;
	jpeg_start_decompress(&info);
	*width = info.output_width;
	*height = info.output_height;
	rgba = malloc((size_t)info.output_width * info.output_height * 4);
	row = malloc((size_t)info.output_width * 3);
	while (info.output_scanline < info.output_height) {
		unsigned char *out = rgba + (size_t)info.output_scanline * info.output_width * 4;

		jpeg_read_scanlines(&info, &row, 1);
		for (x = 0; x < info.output_width; x++) {
			memcpy(out + x * 4, row + x * 3, 3);
			out[x * 4 + 3] = 255;
		}
	}
	jpeg_finish_decompress(&info);
	jpeg_destroy_decompress(&info);
	free(row);
	return rgba;
}

/* ------------------------------------------------------------------ Vulkan basics */

static VkInstance instance;
static VkPhysicalDevice physical;
static VkDevice device;
static VkQueue queue;
static uint32_t queueFamily;
static VkCommandBuffer cmd;
static VkFence fence;

typedef struct {
	VkBuffer buffer;
	VkDeviceMemory memory;
	VkDeviceAddress address;
	VkDeviceSize size;
} buffer_t;

typedef struct {
	VkImage image;
	VkImageView view;
} image_t;

static uint32_t MemoryType(uint32_t bits, VkMemoryPropertyFlags want) {
	VkPhysicalDeviceMemoryProperties props;
	uint32_t i;

	vkGetPhysicalDeviceMemoryProperties(physical, &props);
	for (i = 0; i < props.memoryTypeCount; i++)
		if ((bits & (1u << i)) && (props.memoryTypes[i].propertyFlags & want) == want)
			return i;
	Die("no suitable video memory");
	return 0;
}

static buffer_t CreateBuffer(VkDeviceSize size, VkBufferUsageFlags usage, int hostVisible) {
	VkBufferCreateInfo info = { VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
	VkMemoryAllocateFlagsInfo flags = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO };
	VkMemoryAllocateInfo alloc = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
	VkBufferDeviceAddressInfo address = { VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO };
	VkMemoryRequirements need;
	buffer_t b;

	b.size = size ? size : 16;
	info.size = b.size;
	info.usage = usage | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
	VK(vkCreateBuffer(device, &info, NULL, &b.buffer));
	vkGetBufferMemoryRequirements(device, b.buffer, &need);
	flags.flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;
	alloc.pNext = &flags;
	alloc.allocationSize = need.size;
	alloc.memoryTypeIndex = MemoryType(need.memoryTypeBits, hostVisible
		? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
		: VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	VK(vkAllocateMemory(device, &alloc, NULL, &b.memory));
	VK(vkBindBufferMemory(device, b.buffer, b.memory, 0));
	address.buffer = b.buffer;
	b.address = vkGetBufferDeviceAddress(device, &address);
	return b;
}

static void DestroyBuffer(buffer_t *b) {
	vkDestroyBuffer(device, b->buffer, NULL);
	vkFreeMemory(device, b->memory, NULL);
}

static void Begin(void) {
	VkCommandBufferBeginInfo begin = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };

	VK(vkResetCommandBuffer(cmd, 0));
	VK(vkBeginCommandBuffer(cmd, &begin));
}

static void SubmitAndWait(VkSemaphore wait, VkSemaphore signal) {
	VkSubmitInfo submit = { VK_STRUCTURE_TYPE_SUBMIT_INFO };
	VkPipelineStageFlags stage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;

	VK(vkEndCommandBuffer(cmd));
	submit.commandBufferCount = 1;
	submit.pCommandBuffers = &cmd;
	if (wait) {
		submit.waitSemaphoreCount = 1;
		submit.pWaitSemaphores = &wait;
		submit.pWaitDstStageMask = &stage;
	}
	if (signal) {
		submit.signalSemaphoreCount = 1;
		submit.pSignalSemaphores = &signal;
	}
	VK(vkQueueSubmit(queue, 1, &submit, fence));
	VK(vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX));
	VK(vkResetFences(device, 1, &fence));
}

// A buffer in video memory holding a copy of data
static buffer_t Upload(const void *data, VkDeviceSize size, VkBufferUsageFlags usage) {
	buffer_t staging = CreateBuffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 1);
	buffer_t b = CreateBuffer(size, usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT, 0);
	VkBufferCopy copy = { 0, 0, 0 };
	void *mapped;

	VK(vkMapMemory(device, staging.memory, 0, VK_WHOLE_SIZE, 0, &mapped));
	if (size)
		memcpy(mapped, data, (size_t)size);
	vkUnmapMemory(device, staging.memory);
	copy.size = staging.size;
	Begin();
	vkCmdCopyBuffer(cmd, staging.buffer, b.buffer, 1, &copy);
	SubmitAndWait(VK_NULL_HANDLE, VK_NULL_HANDLE);
	DestroyBuffer(&staging);
	return b;
}

static void Barrier(VkImage image, VkImageLayout from, VkImageLayout to) {
	VkImageMemoryBarrier barrier = { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER };

	barrier.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
	barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
	barrier.oldLayout = from;
	barrier.newLayout = to;
	barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = image;
	barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	barrier.subresourceRange.levelCount = 1;
	barrier.subresourceRange.layerCount = VK_REMAINING_ARRAY_LAYERS;
	vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
		0, 0, NULL, 0, NULL, 1, &barrier);
}

static image_t CreateImage(VkFormat format, uint32_t width, uint32_t height, uint32_t layers,
		VkImageUsageFlags usage, const void *data, VkDeviceSize size) {
	VkImageCreateInfo info = { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
	VkImageViewCreateInfo view = { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
	VkMemoryAllocateInfo alloc = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
	VkMemoryRequirements need;
	VkDeviceMemory memory;
	image_t image;

	info.imageType = VK_IMAGE_TYPE_2D;
	info.format = format;
	info.extent.width = width;
	info.extent.height = height;
	info.extent.depth = 1;
	info.mipLevels = 1;
	info.arrayLayers = layers;
	info.samples = VK_SAMPLE_COUNT_1_BIT;
	info.usage = usage | (data ? VK_IMAGE_USAGE_TRANSFER_DST_BIT : 0);
	VK(vkCreateImage(device, &info, NULL, &image.image));
	vkGetImageMemoryRequirements(device, image.image, &need);
	alloc.allocationSize = need.size;
	alloc.memoryTypeIndex = MemoryType(need.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	VK(vkAllocateMemory(device, &alloc, NULL, &memory));
	VK(vkBindImageMemory(device, image.image, memory, 0));

	view.image = image.image;
	view.viewType = layers > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D;
	view.format = format;
	view.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	view.subresourceRange.levelCount = 1;
	view.subresourceRange.layerCount = layers;
	VK(vkCreateImageView(device, &view, NULL, &image.view));

	Begin();
	if (data) {
		buffer_t staging = CreateBuffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 1);
		VkBufferImageCopy copy = { 0 };
		void *mapped;

		VK(vkMapMemory(device, staging.memory, 0, VK_WHOLE_SIZE, 0, &mapped));
		memcpy(mapped, data, (size_t)size);
		vkUnmapMemory(device, staging.memory);
		copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		copy.imageSubresource.layerCount = layers;
		copy.imageExtent = info.extent;
		Barrier(image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
		vkCmdCopyBufferToImage(cmd, staging.buffer, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
		Barrier(image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
		SubmitAndWait(VK_NULL_HANDLE, VK_NULL_HANDLE);
		DestroyBuffer(&staging);
	} else {
		Barrier(image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
		SubmitAndWait(VK_NULL_HANDLE, VK_NULL_HANDLE);
	}
	return image;
}

/* ------------------------------------------------------------------ device */

static void CreateInstance(SDL_Window *window) {
	VkApplicationInfo app = { VK_STRUCTURE_TYPE_APPLICATION_INFO };
	VkInstanceCreateInfo info = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO };
	const char *extensions[16];
	const char *layer = "VK_LAYER_KHRONOS_validation";
	unsigned count = 16;

#define LOAD_GLOBAL(name) name = (PFN_##name)vkGetInstanceProcAddr(NULL, #name);
	GLOBAL_FUNCTIONS(LOAD_GLOBAL)

	if (window && !SDL_Vulkan_GetInstanceExtensions(window, &count, extensions))
		Die(SDL_GetError());
	app.apiVersion = VK_API_VERSION_1_2;
	info.pApplicationInfo = &app;
	info.enabledExtensionCount = window ? count : 0;
	info.ppEnabledExtensionNames = extensions;
	if (SDL_getenv("RTSPIKE_VALIDATE")) {
		info.enabledLayerCount = 1;
		info.ppEnabledLayerNames = &layer;
	}
	VK(vkCreateInstance(&info, NULL, &instance));

#define LOAD_INSTANCE(name) name = (PFN_##name)vkGetInstanceProcAddr(instance, #name);
	INSTANCE_FUNCTIONS(LOAD_INSTANCE)
	SURFACE_FUNCTIONS(LOAD_INSTANCE)
}

static int HasExtension(VkPhysicalDevice gpu, const char *name) {
	uint32_t count = 0, i;
	VkExtensionProperties *list;
	int found = 0;

	vkEnumerateDeviceExtensionProperties(gpu, NULL, &count, NULL);
	list = calloc(count, sizeof(*list));
	vkEnumerateDeviceExtensionProperties(gpu, NULL, &count, list);
	for (i = 0; i < count; i++)
		found |= !strcmp(list[i].extensionName, name);
	free(list);
	return found;
}

static void CreateDevice(VkSurfaceKHR surface) {
	const char *extensions[] = {
		VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME, VK_KHR_RAY_QUERY_EXTENSION_NAME,
		VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME, VK_KHR_SWAPCHAIN_EXTENSION_NAME
	};
	VkPhysicalDevice gpus[8];
	uint32_t count = 8, i, f;
	int best = -1;

	vkEnumeratePhysicalDevices(instance, &count, gpus);
	for (i = 0; i < count; i++) {
		VkPhysicalDeviceProperties props;
		VkQueueFamilyProperties families[16];
		uint32_t numFamilies = 16;
		int score;

		vkGetPhysicalDeviceProperties(gpus[i], &props);
		printf("GPU %u: %s, ray queries: %s\n", i, props.deviceName,
			HasExtension(gpus[i], VK_KHR_RAY_QUERY_EXTENSION_NAME) ? "yes" : "no");
		if (!HasExtension(gpus[i], VK_KHR_RAY_QUERY_EXTENSION_NAME))
			continue;
		score = props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 2 : 1;
		vkGetPhysicalDeviceQueueFamilyProperties(gpus[i], &numFamilies, families);
		for (f = 0; f < numFamilies; f++) {
			VkBool32 present = VK_TRUE;

			if (surface)
				vkGetPhysicalDeviceSurfaceSupportKHR(gpus[i], f, surface, &present);
			if (present && (families[f].queueFlags & VK_QUEUE_GRAPHICS_BIT) && score > best) {
				best = score;
				physical = gpus[i];
				queueFamily = f;
			}
		}
	}
	if (best < 0)
		Die("no graphics card here supports Vulkan ray queries");

	{
		VkPhysicalDeviceRayQueryFeaturesKHR rayQuery = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR };
		VkPhysicalDeviceAccelerationStructureFeaturesKHR accel = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR };
		VkPhysicalDeviceVulkan12Features v12 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES };
		VkPhysicalDeviceFeatures2 features = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2 };
		VkDeviceQueueCreateInfo queueInfo = { VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO };
		VkDeviceCreateInfo info = { VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO };
		VkPhysicalDeviceProperties props;
		const float priority = 1;

		rayQuery.rayQuery = VK_TRUE;
		rayQuery.pNext = &accel;
		accel.accelerationStructure = VK_TRUE;
		accel.pNext = &v12;
		v12.bufferDeviceAddress = VK_TRUE;
		v12.runtimeDescriptorArray = VK_TRUE;
		v12.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
		v12.descriptorBindingVariableDescriptorCount = VK_TRUE;
		features.pNext = &rayQuery;
		features.features.textureCompressionBC = VK_TRUE;
		queueInfo.queueFamilyIndex = queueFamily;
		queueInfo.queueCount = 1;
		queueInfo.pQueuePriorities = &priority;
		info.pNext = &features;
		info.queueCreateInfoCount = 1;
		info.pQueueCreateInfos = &queueInfo;
		info.enabledExtensionCount = surface ? 4 : 3;
		info.ppEnabledExtensionNames = extensions;
		VK(vkCreateDevice(physical, &info, NULL, &device));
		vkGetPhysicalDeviceProperties(physical, &props);
		printf("using %s\n", props.deviceName);
	}

#define LOAD_DEVICE(name) name = (PFN_##name)vkGetDeviceProcAddr(device, #name);
	DEVICE_FUNCTIONS(LOAD_DEVICE)
	SWAPCHAIN_FUNCTIONS(LOAD_DEVICE)
	vkGetDeviceQueue(device, queueFamily, 0, &queue);

	{
		VkCommandPoolCreateInfo pool = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO };
		VkCommandBufferAllocateInfo alloc = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
		VkFenceCreateInfo fenceInfo = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
		VkCommandPool commandPool;

		pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
		pool.queueFamilyIndex = queueFamily;
		VK(vkCreateCommandPool(device, &pool, NULL, &commandPool));
		alloc.commandPool = commandPool;
		alloc.commandBufferCount = 1;
		VK(vkAllocateCommandBuffers(device, &alloc, &cmd));
		VK(vkCreateFence(device, &fenceInfo, NULL, &fence));
	}
}

/* ------------------------------------------------------------------ acceleration structures */

static VkAccelerationStructureKHR BuildStructure(VkAccelerationStructureTypeKHR type,
		const VkAccelerationStructureGeometryKHR *geometry, uint32_t primitives) {
	VkAccelerationStructureBuildGeometryInfoKHR build = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR };
	VkAccelerationStructureBuildSizesInfoKHR sizes = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR };
	VkAccelerationStructureCreateInfoKHR info = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR };
	VkAccelerationStructureBuildRangeInfoKHR range = { 0 };
	const VkAccelerationStructureBuildRangeInfoKHR *ranges = &range;
	VkAccelerationStructureKHR structure;
	buffer_t storage, scratch;

	build.type = type;
	build.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
	build.geometryCount = 1;
	build.pGeometries = geometry;
	vkGetAccelerationStructureBuildSizesKHR(device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
		&build, &primitives, &sizes);

	storage = CreateBuffer(sizes.accelerationStructureSize, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR, 0);
	// over-allocate so the start can be rounded up to any scratch alignment in use
	scratch = CreateBuffer(sizes.buildScratchSize + 256, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, 0);
	info.buffer = storage.buffer;
	info.size = sizes.accelerationStructureSize;
	info.type = type;
	VK(vkCreateAccelerationStructureKHR(device, &info, NULL, &structure));

	build.dstAccelerationStructure = structure;
	build.scratchData.deviceAddress = (scratch.address + 255) & ~(VkDeviceAddress)255;
	range.primitiveCount = primitives;
	Begin();
	vkCmdBuildAccelerationStructuresKHR(cmd, 1, &build, &ranges);
	SubmitAndWait(VK_NULL_HANDLE, VK_NULL_HANDLE);
	DestroyBuffer(&scratch);
	return structure;
}

typedef struct {
	buffer_t verts, indices, triangles, materials, lamps, meter;
	image_t lightmaps, *textures;
	VkAccelerationStructureKHR top;
} gpuScene_t;

// Triangles are grouped: solid, then with holes, then blended. Each group is one instance.
static int Group(const scene_t *s, uint32_t tri) {
	uint32_t material, flags;

	memcpy(&material, s->triangles + tri * 8, 4);
	memcpy(&flags, s->materials + material * 8 + 4, 4);
	return tri >= s->numOpaque ? 2 : flags & 7 ? 1 : 0;
}

static int32_t *meter;		// the shader's Meter block

// Reads and clears the brightness of the picture just drawn
static float TakeAverage(void) {
	const float average = meter[1] ? expf(meter[0] / 256.0f / meter[1]) : RT_EXPOSURE_REFERENCE;

	meter[0] = meter[1] = 0;
	return average;
}

static void UploadScene(const scene_t *s, gpuScene_t *g) {
	const uint32_t numTris = s->numOpaque + s->numBlend;
	const VkBufferUsageFlags input = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
		VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR;
	unsigned char *indices = malloc((size_t)numTris * 12 + 1), *triangles = malloc((size_t)numTris * 8 + 1);
	uint32_t first[3], count[3], out = 0, i;
	VkAccelerationStructureInstanceKHR instances[3];
	int group, numInstances = 0;

	for (group = 0; group < 3; group++) {
		first[group] = out;
		for (i = 0; i < numTris; i++) {
			if (Group(s, i) != group)
				continue;
			memcpy(indices + out * 12, s->indices + i * 12, 12);
			memcpy(triangles + out * 8, s->triangles + i * 8, 8);
			out++;
		}
		count[group] = out - first[group];
	}

	g->verts = Upload(s->verts, (VkDeviceSize)s->numVerts * 32, input);
	g->indices = Upload(indices, (VkDeviceSize)numTris * 12, input);
	g->triangles = Upload(triangles, (VkDeviceSize)numTris * 8, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
	g->materials = Upload(s->materials, (VkDeviceSize)s->numMaterials * 8, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
	g->lamps = Upload(s->lamps, (VkDeviceSize)s->numLamps * 32, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
	free(indices);
	free(triangles);
	// read back by the host every frame
	g->meter = CreateBuffer(8, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, 1);
	VK(vkMapMemory(device, g->meter.memory, 0, VK_WHOLE_SIZE, 0, (void **)&meter));
	meter[0] = meter[1] = 0;

	for (group = 0; group < 3; group++) {
		VkAccelerationStructureGeometryKHR geometry = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR };
		VkAccelerationStructureGeometryTrianglesDataKHR *t = &geometry.geometry.triangles;
		VkAccelerationStructureDeviceAddressInfoKHR address = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR };
		VkAccelerationStructureInstanceKHR *in;

		if (!count[group])
			continue;
		geometry.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
		geometry.flags = group == 0 ? VK_GEOMETRY_OPAQUE_BIT_KHR : VK_GEOMETRY_NO_DUPLICATE_ANY_HIT_INVOCATION_BIT_KHR;
		t->sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
		t->vertexFormat = VK_FORMAT_R32G32B32_SFLOAT;
		t->vertexData.deviceAddress = g->verts.address;
		t->vertexStride = 32;
		t->maxVertex = s->numVerts - 1;
		t->indexType = VK_INDEX_TYPE_UINT32;
		t->indexData.deviceAddress = g->indices.address + (VkDeviceSize)first[group] * 12;

		address.accelerationStructure = BuildStructure(VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
			&geometry, count[group]);
		in = &instances[numInstances++];
		memset(in, 0, sizeof(*in));
		in->transform.matrix[0][0] = in->transform.matrix[1][1] = in->transform.matrix[2][2] = 1;
		in->instanceCustomIndex = first[group];
		in->mask = group == 2 ? 2 : 1;
		in->flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
		in->accelerationStructureReference = vkGetAccelerationStructureDeviceAddressKHR(device, &address);
	}
	if (!numInstances)
		Die("the scene has no triangles");

	{
		VkAccelerationStructureGeometryKHR geometry = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR };
		buffer_t list = Upload(instances, (VkDeviceSize)numInstances * sizeof(instances[0]),
			VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR);

		geometry.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
		geometry.geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
		geometry.geometry.instances.data.deviceAddress = list.address;
		g->top = BuildStructure(VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR, &geometry, numInstances);
		DestroyBuffer(&list);
	}

	{
		const size_t texels = (size_t)LIGHTMAP_SIZE * LIGHTMAP_SIZE;
		const uint32_t layers = s->numLightmaps ? s->numLightmaps : 1;
		unsigned char *rgba = calloc(texels * 4, layers);
		size_t p;

		for (p = 0; p < texels * s->numLightmaps; p++) {
			memcpy(rgba + p * 4, s->lightmaps + p * 3, 3);
			rgba[p * 4 + 3] = 255;
		}
		// the shader wants an array view even for a single layer
		g->lightmaps = CreateImage(VK_FORMAT_R8G8B8A8_UNORM, LIGHTMAP_SIZE, LIGHTMAP_SIZE,
			layers > 1 ? layers : 2,
			VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, NULL, 0);
		{
			buffer_t staging = CreateBuffer(texels * 4 * layers, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 1);
			VkBufferImageCopy copy = { 0 };
			void *mapped;

			VK(vkMapMemory(device, staging.memory, 0, VK_WHOLE_SIZE, 0, &mapped));
			memcpy(mapped, rgba, texels * 4 * layers);
			vkUnmapMemory(device, staging.memory);
			copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			copy.imageSubresource.layerCount = layers;
			copy.imageExtent.width = copy.imageExtent.height = LIGHTMAP_SIZE;
			copy.imageExtent.depth = 1;
			Begin();
			vkCmdCopyBufferToImage(cmd, staging.buffer, g->lightmaps.image, VK_IMAGE_LAYOUT_GENERAL, 1, &copy);
			Barrier(g->lightmaps.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
			SubmitAndWait(VK_NULL_HANDLE, VK_NULL_HANDLE);
			DestroyBuffer(&staging);
		}
		free(rgba);
	}

	g->textures = calloc(s->numTextures, sizeof(*g->textures));
	for (i = 0; i < s->numTextures; i++) {
		static const VkFormat formats[] = { VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_BC1_RGBA_UNORM_BLOCK,
			VK_FORMAT_BC2_UNORM_BLOCK, VK_FORMAT_BC3_UNORM_BLOCK };
		const texture_t *t = &s->textures[i];

		if (t->format == 4) {
			uint32_t width, height;
			unsigned char *rgba = DecodeJpeg(t->data, t->size, &width, &height);

			g->textures[i] = CreateImage(VK_FORMAT_R8G8B8A8_UNORM, width, height, 1,
				VK_IMAGE_USAGE_SAMPLED_BIT, rgba, (VkDeviceSize)width * height * 4);
			free(rgba);
		} else if (t->format < 4) {
			g->textures[i] = CreateImage(formats[t->format], t->width, t->height, 1,
				VK_IMAGE_USAGE_SAMPLED_BIT, t->data, t->size);
		} else {
			Die("unknown texture format");
		}
	}
}

/* ------------------------------------------------------------------ pipeline */

typedef struct {
	float origin[4], forward[4], right[4], up[4];
	float sunDir[4], sunColour[4], skyColour[4];
	uint32_t frame, mode, lampCount, flags;
} push_t;

static VkPipeline pipeline;
static VkPipelineLayout pipelineLayout;
static VkDescriptorSet set;

static void CreatePipeline(const scene_t *s, const gpuScene_t *g, image_t accum, image_t picture) {
	static const VkDescriptorType types[11] = {
		VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
		VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
		VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
		VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
		VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER
	};
	VkDescriptorSetLayoutBinding bindings[11] = { { 0 } };
	VkDescriptorBindingFlags bindingFlags[11] = { 0 };
	VkDescriptorSetLayoutBindingFlagsCreateInfo flagsInfo = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO };
	VkDescriptorSetLayoutCreateInfo layoutInfo = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
	VkPipelineLayoutCreateInfo pipelineLayoutInfo = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
	VkShaderModuleCreateInfo moduleInfo = { VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
	VkComputePipelineCreateInfo pipelineInfo = { VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO };
	VkDescriptorPoolSize poolSizes[11];
	VkDescriptorPoolCreateInfo poolInfo = { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
	VkDescriptorSetVariableDescriptorCountAllocateInfo variable = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_VARIABLE_DESCRIPTOR_COUNT_ALLOCATE_INFO };
	VkDescriptorSetAllocateInfo allocInfo = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
	VkSamplerCreateInfo samplerInfo = { VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
	VkPushConstantRange range = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push_t) };
	VkDescriptorSetLayout layout;
	VkDescriptorPool pool;
	VkShaderModule module;
	VkSampler repeat, clamp;
	VkWriteDescriptorSetAccelerationStructureKHR structureWrite = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR };
	VkWriteDescriptorSet write;
	const buffer_t *buffers[5];
	uint32_t i;

	samplerInfo.magFilter = samplerInfo.minFilter = VK_FILTER_LINEAR;
	VK(vkCreateSampler(device, &samplerInfo, NULL, &repeat));
	samplerInfo.addressModeU = samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	VK(vkCreateSampler(device, &samplerInfo, NULL, &clamp));

	for (i = 0; i < 11; i++) {
		bindings[i].binding = i;
		bindings[i].descriptorType = types[i];
		bindings[i].descriptorCount = i == 10 ? s->numTextures : 1;
		bindings[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
		poolSizes[i].type = types[i];
		poolSizes[i].descriptorCount = bindings[i].descriptorCount;
	}
	bindingFlags[10] = VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT;
	flagsInfo.bindingCount = 11;
	flagsInfo.pBindingFlags = bindingFlags;
	layoutInfo.pNext = &flagsInfo;
	layoutInfo.bindingCount = 11;
	layoutInfo.pBindings = bindings;
	VK(vkCreateDescriptorSetLayout(device, &layoutInfo, NULL, &layout));

	pipelineLayoutInfo.setLayoutCount = 1;
	pipelineLayoutInfo.pSetLayouts = &layout;
	pipelineLayoutInfo.pushConstantRangeCount = 1;
	pipelineLayoutInfo.pPushConstantRanges = &range;
	VK(vkCreatePipelineLayout(device, &pipelineLayoutInfo, NULL, &pipelineLayout));

	moduleInfo.codeSize = sizeof(rtspike_spv);
	moduleInfo.pCode = rtspike_spv;
	VK(vkCreateShaderModule(device, &moduleInfo, NULL, &module));
	pipelineInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	pipelineInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
	pipelineInfo.stage.module = module;
	pipelineInfo.stage.pName = "main";
	pipelineInfo.layout = pipelineLayout;
	VK(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, NULL, &pipeline));

	poolInfo.maxSets = 1;
	poolInfo.poolSizeCount = 11;
	poolInfo.pPoolSizes = poolSizes;
	VK(vkCreateDescriptorPool(device, &poolInfo, NULL, &pool));
	variable.descriptorSetCount = 1;
	variable.pDescriptorCounts = &s->numTextures;
	allocInfo.pNext = &variable;
	allocInfo.descriptorPool = pool;
	allocInfo.descriptorSetCount = 1;
	allocInfo.pSetLayouts = &layout;
	VK(vkAllocateDescriptorSets(device, &allocInfo, &set));

	buffers[0] = &g->verts;
	buffers[1] = &g->indices;
	buffers[2] = &g->triangles;
	buffers[3] = &g->materials;
	buffers[4] = &g->lamps;
	for (i = 0; i < 10 + s->numTextures; i++) {
		VkDescriptorBufferInfo bufferInfo = { 0, 0, VK_WHOLE_SIZE };
		VkDescriptorImageInfo imageInfo = { 0 };

		memset(&write, 0, sizeof(write));
		write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		write.dstSet = set;
		write.dstBinding = i < 10 ? i : 10;
		write.dstArrayElement = i < 10 ? 0 : i - 10;
		write.descriptorCount = 1;
		write.descriptorType = types[write.dstBinding];
		if (i == 0) {
			structureWrite.accelerationStructureCount = 1;
			structureWrite.pAccelerationStructures = &g->top;
			write.pNext = &structureWrite;
		} else if (i <= 2) {
			imageInfo.imageView = i == 1 ? accum.view : picture.view;
			imageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
			write.pImageInfo = &imageInfo;
		} else if (i <= 7) {
			bufferInfo.buffer = buffers[i - 3]->buffer;
			write.pBufferInfo = &bufferInfo;
		} else if (i == 9) {
			bufferInfo.buffer = g->meter.buffer;
			write.pBufferInfo = &bufferInfo;
		} else {
			imageInfo.sampler = i == 8 ? clamp : repeat;
			imageInfo.imageView = i == 8 ? g->lightmaps.view : g->textures[i - 10].view;
			imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			write.pImageInfo = &imageInfo;
		}
		vkUpdateDescriptorSets(device, 1, &write, 0, NULL);
	}
}

static void Trace(const push_t *push, uint32_t width, uint32_t height) {
	VkMemoryBarrier barrier = { VK_STRUCTURE_TYPE_MEMORY_BARRIER };

	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipelineLayout, 0, 1, &set, 0, NULL);
	vkCmdPushConstants(cmd, pipelineLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(*push), push);
	vkCmdDispatch(cmd, (width + 7) / 8, (height + 7) / 8, 1);
	barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
	barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_HOST_READ_BIT;
	vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
		VK_PIPELINE_STAGE_ALL_COMMANDS_BIT | VK_PIPELINE_STAGE_HOST_BIT,
		0, 1, &barrier, 0, NULL, 0, NULL);
}

/* ------------------------------------------------------------------ view */

typedef struct {
	float pos[3], pitch, yaw, hour;
	int baked, flags;		// FLAG_ bits, as in the shader
} view_t;

static void FillPush(const scene_t *s, const rtMapSun_t *map, const view_t *v, uint32_t width,
		uint32_t height, push_t *push) {
	const float p = v->pitch * PI / 180, y = v->yaw * PI / 180;
	rtLighting_t light;
	int i;

	memset(push, 0, sizeof(*push));
	RT_Lighting(map, v->hour, &light);
	for (i = 0; i < 3; i++) {
		push->origin[i] = v->pos[i];
		push->sunDir[i] = light.dir[i];
		push->sunColour[i] = light.sunColour[i];
		push->skyColour[i] = light.skyColour[i];
	}
	// Quake angles: positive pitch looks down, yaw turns left
	push->forward[0] = cosf(p) * cosf(y);
	push->forward[1] = cosf(p) * sinf(y);
	push->forward[2] = -sinf(p);
	push->right[0] = sinf(y);
	push->right[1] = -cosf(y);
	push->up[0] = sinf(p) * cosf(y);
	push->up[1] = sinf(p) * sinf(y);
	push->up[2] = cosf(p);
	push->origin[3] = tanf(HFOV * PI / 360);
	push->forward[3] = push->origin[3] * height / width;
	push->right[3] = v->hour;
	push->up[3] = light.lampScale;
	push->mode = v->baked;
	push->lampCount = s->numLamps;
	push->flags = v->flags;
}

static void SaveShot(const char *path, image_t picture, uint32_t width, uint32_t height) {
	buffer_t out = CreateBuffer((VkDeviceSize)width * height * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, 1);
	VkBufferImageCopy copy = { 0 };
	unsigned char *pixels;
	FILE *f;
	uint32_t i;

	copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	copy.imageSubresource.layerCount = 1;
	copy.imageExtent.width = width;
	copy.imageExtent.height = height;
	copy.imageExtent.depth = 1;
	Begin();
	vkCmdCopyImageToBuffer(cmd, picture.image, VK_IMAGE_LAYOUT_GENERAL, out.buffer, 1, &copy);
	SubmitAndWait(VK_NULL_HANDLE, VK_NULL_HANDLE);
	VK(vkMapMemory(device, out.memory, 0, VK_WHOLE_SIZE, 0, (void **)&pixels));
	f = fopen(path, "wb");
	if (!f)
		Die("cannot write the screenshot");
	fprintf(f, "P6\n%u %u\n255\n", width, height);
	for (i = 0; i < width * height; i++)
		fwrite(pixels + i * 4, 1, 3, f);
	fclose(f);
	vkUnmapMemory(device, out.memory);
	DestroyBuffer(&out);
}

static VkSwapchainKHR swapchain;
static VkImage swapImages[8];
static uint32_t swapCount;
static VkExtent2D swapExtent;

static void CreateSwapchain(VkSurfaceKHR surface, uint32_t width, uint32_t height) {
	VkSwapchainCreateInfoKHR info = { VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR };
	VkSurfaceCapabilitiesKHR caps;
	VkSurfaceFormatKHR formats[64], chosen;
	uint32_t count = 64, i;

	VK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &caps));
	vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &count, formats);
	chosen = formats[0];
	for (i = 0; i < count; i++)
		if (formats[i].format == VK_FORMAT_B8G8R8A8_UNORM || formats[i].format == VK_FORMAT_R8G8B8A8_UNORM) {
			chosen = formats[i];
			break;
		}
	swapExtent = caps.currentExtent;
	if (swapExtent.width == UINT32_MAX) {
		swapExtent.width = width;
		swapExtent.height = height;
	}
	info.surface = surface;
	info.minImageCount = caps.minImageCount < 2 ? 2 : caps.minImageCount;
	info.imageFormat = chosen.format;
	info.imageColorSpace = chosen.colorSpace;
	info.imageExtent = swapExtent;
	info.imageArrayLayers = 1;
	info.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
	info.preTransform = caps.currentTransform;
	info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
	info.presentMode = VK_PRESENT_MODE_FIFO_KHR;
	info.clipped = VK_TRUE;
	VK(vkCreateSwapchainKHR(device, &info, NULL, &swapchain));
	swapCount = 8;
	VK(vkGetSwapchainImagesKHR(device, swapchain, &swapCount, swapImages));
}

static void Run(SDL_Window *window, VkSurfaceKHR surface, const scene_t *s, const rtMapSun_t *map,
		view_t view, image_t picture, uint32_t width, uint32_t height) {
	VkSemaphoreCreateInfo semaphoreInfo = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
	VkSemaphore acquired, drawn;
	push_t push, last = { { 0 } };
	Uint32 before = SDL_GetTicks(), titled = 0;
	uint32_t frame = 0, index, frames = 0;
	float exposure = 0.8f;
	int running = 1, cycle = 0, sliding = 0;

	VK(vkCreateSemaphore(device, &semaphoreInfo, NULL, &acquired));
	VK(vkCreateSemaphore(device, &semaphoreInfo, NULL, &drawn));
	CreateSwapchain(surface, width, height);

	while (running) {
		const Uint8 *keys = SDL_GetKeyboardState(NULL);
		const Uint32 now = SDL_GetTicks();
		const float dt = (now - before) / 1000.0f;
		const float speed = (keys[SDL_SCANCODE_LSHIFT] ? 900.0f : 250.0f) * dt;
		VkPresentInfoKHR present = { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR };
		VkImageBlit blit = { { 0 } };
		SDL_Event e;
		VkResult result;
		float forward, side;
		int windowW, windowH;

		before = now;
		SDL_GetWindowSize(window, &windowW, &windowH);
		while (SDL_PollEvent(&e)) {
			if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE))
				running = 0;
			if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_t)
				cycle = !cycle;
			if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_l)
				view.baked = !view.baked;
			if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_b)
				view.flags ^= FLAG_BOUNCE;
			if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_n)
				view.flags ^= FLAG_BUMPS;
			if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_g)
				view.flags ^= FLAG_SPECULAR;
			if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_o)
				view.flags ^= FLAG_OCCLUSION;
			if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_p)
				view.flags ^= FLAG_PARALLAX;
			if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT)
				sliding = e.button.y > windowH - 44;
			if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT)
				sliding = 0;
			if (e.type == SDL_MOUSEMOTION && (e.motion.state & SDL_BUTTON_RMASK)) {
				view.yaw -= e.motion.xrel * 0.2f;
				view.pitch += e.motion.yrel * 0.2f;
				view.pitch = view.pitch > 89 ? 89 : view.pitch < -89 ? -89 : view.pitch;
			}
		}
		if (sliding) {
			int x;

			SDL_GetMouseState(&x, NULL);
			view.hour = ((float)x / windowW - 0.1f) / 0.8f * 24;
			view.hour = view.hour < 0 ? 0 : view.hour > 24 ? 24 : view.hour;
		}
		view.hour += (keys[SDL_SCANCODE_RIGHTBRACKET] - keys[SDL_SCANCODE_LEFTBRACKET]) * dt * 3;
		view.hour += cycle * dt;		// one game hour a second
		view.hour = view.hour < 0 ? view.hour + 24 : view.hour > 24 ? view.hour - 24 : view.hour;

		forward = (float)(keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S]) * speed;
		side = (float)(keys[SDL_SCANCODE_D] - keys[SDL_SCANCODE_A]) * speed;
		view.pos[0] += cosf(view.yaw * PI / 180) * forward + sinf(view.yaw * PI / 180) * side;
		view.pos[1] += sinf(view.yaw * PI / 180) * forward - cosf(view.yaw * PI / 180) * side;
		view.pos[2] += (keys[SDL_SCANCODE_SPACE] - keys[SDL_SCANCODE_LCTRL]) * speed;

		// Samples add up while nothing moves
		FillPush(s, map, &view, width, height, &push);
		push.flags |= WINDOW_SAMPLES << 8;
		frame = memcmp(&push, &last, sizeof(push)) ? 0 : frame + 1;
		last = push;
		push.frame = frame;
		// set after the comparison: adapting must not restart the adding up
		exposure += (RT_Exposure(TakeAverage(), push.up[3]) - exposure) * (dt * 3 > 1 ? 1 : dt * 3);
		push.sunDir[3] = exposure;

		result = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, acquired, VK_NULL_HANDLE, &index);
		if (result != VK_ERROR_OUT_OF_DATE_KHR) {
			if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
				VK(result);
			Begin();
			Trace(&push, width, height);
			Barrier(swapImages[index], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
			blit.srcSubresource.aspectMask = blit.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			blit.srcSubresource.layerCount = blit.dstSubresource.layerCount = 1;
			blit.srcOffsets[1].x = width;
			blit.srcOffsets[1].y = height;
			blit.dstOffsets[1].x = swapExtent.width;
			blit.dstOffsets[1].y = swapExtent.height;
			blit.srcOffsets[1].z = blit.dstOffsets[1].z = 1;
			vkCmdBlitImage(cmd, picture.image, VK_IMAGE_LAYOUT_GENERAL, swapImages[index],
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_LINEAR);
			Barrier(swapImages[index], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
			SubmitAndWait(acquired, drawn);
			present.waitSemaphoreCount = 1;
			present.pWaitSemaphores = &drawn;
			present.swapchainCount = 1;
			present.pSwapchains = &swapchain;
			present.pImageIndices = &index;
			result = vkQueuePresentKHR(queue, &present);
		}
		if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
			vkDeviceWaitIdle(device);
			vkDestroySwapchainKHR(device, swapchain, NULL);
			CreateSwapchain(surface, width, height);
		}

		frames++;
		if (now - titled >= 500) {
			char title[192];

			snprintf(title, sizeof(title), "rtspike | %02d:%02d | %s | bounce %s | bumps %s | gloss %s | occlusion %s | parallax %s | %.0f fps",
				(int)view.hour % 24, (int)(fmodf(view.hour, 1) * 60),
				view.baked ? "baked lightmaps" : "ray traced",
				view.flags & FLAG_BOUNCE ? "on" : "off", view.flags & FLAG_BUMPS ? "on" : "off",
				view.flags & FLAG_SPECULAR ? "on" : "off", view.flags & FLAG_OCCLUSION ? "on" : "off",
				view.flags & FLAG_PARALLAX ? "on" : "off", frames * 1000.0f / (now - titled));
			SDL_SetWindowTitle(window, title);
			printf("%s  pos %.0f %.0f %.0f angles %.0f %.0f\n", title, view.pos[0], view.pos[1],
				view.pos[2], view.pitch, view.yaw);
			titled = now;
			frames = 0;
		}
	}
	vkDeviceWaitIdle(device);
}

int main(int argc, char **argv) {
	const char *path = NULL, *shot = NULL;
	uint32_t width = 1280, height = 720, samples = 32, i;
	scene_t s = { 0 };
	gpuScene_t g = { 0 };
	rtMapSun_t map;
	view_t view = { { 0 } };
	SDL_Window *window = NULL;
	VkSurfaceKHR surface = VK_NULL_HANDLE;
	image_t accum, picture;
	int a, havePos = 0, haveAngles = 0, haveHour = 0;

	view.flags = FLAG_BOUNCE | FLAG_BUMPS | FLAG_SPECULAR | FLAG_OCCLUSION | FLAG_PARALLAX;
	setvbuf(stdout, NULL, _IONBF, 0);
	SDL_SetMainReady();
	for (a = 1; a < argc; a++) {
		if (!strcmp(argv[a], "--hour") && a + 1 < argc) {
			view.hour = (float)atof(argv[++a]);
			haveHour = 1;
		} else if (!strcmp(argv[a], "--pos") && a + 3 < argc) {
			for (i = 0; i < 3; i++)
				view.pos[i] = (float)atof(argv[++a]);
			havePos = 1;
		} else if (!strcmp(argv[a], "--angles") && a + 2 < argc) {
			view.pitch = (float)atof(argv[++a]);
			view.yaw = (float)atof(argv[++a]);
			haveAngles = 1;
		} else if (!strcmp(argv[a], "--size") && a + 2 < argc) {
			width = atoi(argv[++a]);
			height = atoi(argv[++a]);
		} else if (!strcmp(argv[a], "--samples") && a + 1 < argc) {
			samples = atoi(argv[++a]);
		} else if (!strcmp(argv[a], "--shot") && a + 1 < argc) {
			shot = argv[++a];
		} else if (!strcmp(argv[a], "--baked")) {
			view.baked = 1;
		} else if (!strcmp(argv[a], "--no-bounce")) {
			view.flags &= ~FLAG_BOUNCE;
		} else if (!strcmp(argv[a], "--no-bumps")) {
			view.flags &= ~FLAG_BUMPS;
		} else if (!strcmp(argv[a], "--no-gloss")) {
			view.flags &= ~FLAG_SPECULAR;
		} else if (!strcmp(argv[a], "--no-occlusion")) {
			view.flags &= ~FLAG_OCCLUSION;
		} else if (!strcmp(argv[a], "--no-parallax")) {
			view.flags &= ~FLAG_PARALLAX;
		} else {
			path = argv[a];
		}
	}
	if (!path)
		Die("usage: rtspike <scene.rts> (make one with export_scene.py)");

	LoadScene(path, &s);
	map.pitch = s.sun[0];
	map.yaw = s.sun[1];
	memcpy(map.colour, &s.sun[2], sizeof(map.colour));
	memcpy(map.sky, &s.sun[5], sizeof(map.sky));
	map.intensity = s.sun[8];
	if (!havePos)
		memcpy(view.pos, s.spawn, sizeof(view.pos));
	if (!haveAngles)
		view.yaw = s.spawn[3];
	if (!haveHour)
		view.hour = RT_MapHour(&map);

	if (shot) {
		void *loader;
#ifdef _WIN32
		loader = SDL_LoadObject("vulkan-1.dll");
#else
		loader = SDL_LoadObject("libvulkan.so.1");
#endif
		if (!loader)
			Die("Vulkan is not installed");
		vkGetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)SDL_LoadFunction(loader, "vkGetInstanceProcAddr");
		CreateInstance(NULL);
	} else {
		if (SDL_Init(SDL_INIT_VIDEO))
			Die(SDL_GetError());
		window = SDL_CreateWindow("rtspike", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
			width, height, SDL_WINDOW_VULKAN);
		if (!window)
			Die(SDL_GetError());
		vkGetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)SDL_Vulkan_GetVkGetInstanceProcAddr();
		CreateInstance(window);
		if (!SDL_Vulkan_CreateSurface(window, instance, &surface))
			Die(SDL_GetError());
	}
	CreateDevice(surface);

	UploadScene(&s, &g);
	accum = CreateImage(VK_FORMAT_R32G32B32A32_SFLOAT, width, height, 1, VK_IMAGE_USAGE_STORAGE_BIT, NULL, 0);
	picture = CreateImage(VK_FORMAT_R8G8B8A8_UNORM, width, height, 1,
		VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, NULL, 0);
	CreatePipeline(&s, &g, accum, picture);

	if (shot) {
		push_t push;
		Uint32 start = SDL_GetTicks();
		float exposure = 0.8f;

		for (i = 0; i < samples; i++) {
			FillPush(&s, &map, &view, width, height, &push);
			push.frame = i;
			push.sunDir[3] = exposure;
			Begin();
			Trace(&push, width, height);
			SubmitAndWait(VK_NULL_HANDLE, VK_NULL_HANDLE);
			exposure = RT_Exposure(TakeAverage(), push.up[3]);
		}
		printf("%.1f ms per sample, exposure %.2f\n", (SDL_GetTicks() - start) / (double)samples, exposure);
		SaveShot(shot, picture, width, height);
	} else {
		Run(window, surface, &s, &map, view, picture, width, height);
	}
	return 0;
}
