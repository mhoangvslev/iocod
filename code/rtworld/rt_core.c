/*
The Vulkan ray tracer behind the spike viewer and the game's ray-traced world: uploads one scene,
builds its acceleration structures and traces it with rt_world.comp.
*/
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rt_core.h"
#include "rt_weather.h"
#include "rt_world_spv.h"
#include "rt_denoise_spv.h"

#define PI 3.14159265f

#define GLOBAL_FUNCTIONS(X) \
	X(vkCreateInstance) X(vkEnumerateInstanceLayerProperties)

#define INSTANCE_FUNCTIONS(X) \
	X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceProperties) X(vkGetPhysicalDeviceFeatures2) \
	X(vkGetPhysicalDeviceMemoryProperties) X(vkGetPhysicalDeviceQueueFamilyProperties) \
	X(vkEnumerateDeviceExtensionProperties) X(vkCreateDevice) X(vkGetDeviceProcAddr) X(vkDestroyInstance)
#define DEVICE_FUNCTIONS(X) \
	X(vkGetDeviceQueue) X(vkCreateCommandPool) X(vkAllocateCommandBuffers) X(vkBeginCommandBuffer) \
	X(vkEndCommandBuffer) X(vkResetCommandBuffer) X(vkQueueSubmit) \
	X(vkCreateBuffer) X(vkGetBufferMemoryRequirements) X(vkAllocateMemory) X(vkBindBufferMemory) \
	X(vkMapMemory) X(vkUnmapMemory) X(vkDestroyBuffer) X(vkFreeMemory) X(vkGetBufferDeviceAddress) \
	X(vkCreateImage) X(vkGetImageMemoryRequirements) X(vkBindImageMemory) X(vkCreateImageView) \
	X(vkCreateSampler) X(vkCmdPipelineBarrier) X(vkCmdCopyBufferToImage) X(vkCmdCopyImageToBuffer) \
	 X(vkCmdCopyBuffer) X(vkCreateShaderModule) X(vkCreateDescriptorSetLayout) \
	X(vkCreatePipelineLayout) X(vkCreateComputePipelines) X(vkCreateDescriptorPool) \
	X(vkAllocateDescriptorSets) X(vkUpdateDescriptorSets) X(vkCmdBindPipeline) X(vkCmdBindDescriptorSets) \
	X(vkCmdPushConstants) X(vkCmdDispatch) X(vkCreateFence) X(vkWaitForFences) X(vkResetFences) \
	 X(vkCreateAccelerationStructureKHR) X(vkGetAccelerationStructureBuildSizesKHR) \
	X(vkCmdBuildAccelerationStructuresKHR) X(vkGetAccelerationStructureDeviceAddressKHR) \
	X(vkDestroyImage) X(vkDestroyImageView) X(vkDestroyAccelerationStructureKHR) X(vkDestroySampler) \
	X(vkDestroyPipeline) X(vkDestroyPipelineLayout) X(vkDestroyDescriptorPool) \
	X(vkDestroyDescriptorSetLayout) X(vkDestroyShaderModule) X(vkDestroyCommandPool) X(vkDestroyFence) \
	X(vkDestroyDevice)

#define DECLARE(name) static PFN_##name name;
#define DEFINE(name) PFN_##name name;
PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr;
GLOBAL_FUNCTIONS(DECLARE)
INSTANCE_FUNCTIONS(DECLARE)
DEVICE_FUNCTIONS(DECLARE)
RT_SURFACE_FUNCTIONS(DEFINE)
RT_SWAPCHAIN_FUNCTIONS(DEFINE)
RT_SHARED_FUNCTIONS(DEFINE)

static void Printf(const char *format, ...) {
	char text[512];
	va_list args;

	va_start(args, format);
	vsnprintf(text, sizeof(text), format, args);
	va_end(args);
	RT_Print(text);
}

void RT_VulkanError(const char *file, int line, int result) {
	Printf("%s:%d: Vulkan error %d\n", file, line, result);
	RT_Fail("a Vulkan call failed (see the console)");
}

/* ------------------------------------------------------------------ what to free */

typedef struct { VkBuffer buffer; VkImage image; VkImageView view; VkDeviceMemory memory;
	VkAccelerationStructureKHR structure; } kept_t;

static kept_t *kept;
static uint32_t numKept, maxKept;

static void Keep(kept_t k) {
	if (numKept == maxKept) {
		maxKept = maxKept ? maxKept * 2 : 256;
		kept = realloc(kept, maxKept * sizeof(*kept));
		if (!kept)
			RT_Fail("out of memory");
	}
	kept[numKept++] = k;
}

/* ------------------------------------------------------------------ Vulkan basics */

VkInstance rtInstance;
VkPhysicalDevice rtPhysical;
VkDevice rtDevice;
VkQueue rtQueue;
static uint32_t queueFamily;
VkCommandBuffer rtCmd;
static VkFence fence;
static VkCommandPool commandPool;

typedef struct {
	VkBuffer buffer;
	VkDeviceMemory memory;
	VkDeviceAddress address;
	VkDeviceSize size;
} buffer_t;

static int HasMemory(uint32_t bits, VkMemoryPropertyFlags want) {
	VkPhysicalDeviceMemoryProperties props;
	uint32_t i;

	vkGetPhysicalDeviceMemoryProperties(rtPhysical, &props);
	for (i = 0; i < props.memoryTypeCount; i++)
		if ((bits & (1u << i)) && (props.memoryTypes[i].propertyFlags & want) == want)
			return 1;
	return 0;
}

static uint32_t MemoryType(uint32_t bits, VkMemoryPropertyFlags want) {
	VkPhysicalDeviceMemoryProperties props;
	uint32_t i;

	vkGetPhysicalDeviceMemoryProperties(rtPhysical, &props);
	for (i = 0; i < props.memoryTypeCount; i++)
		if ((bits & (1u << i)) && (props.memoryTypes[i].propertyFlags & want) == want)
			return i;
	RT_Fail("no suitable video memory");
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
	VK(vkCreateBuffer(rtDevice, &info, NULL, &b.buffer));
	vkGetBufferMemoryRequirements(rtDevice, b.buffer, &need);
	flags.flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;
	alloc.pNext = &flags;
	alloc.allocationSize = need.size;
	// what the host reads every frame should be in cached memory: uncached reads are very slow
	alloc.memoryTypeIndex = MemoryType(need.memoryTypeBits, !hostVisible ? VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT
		: VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
		  (hostVisible == 2 && HasMemory(need.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
			VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT)
			? VK_MEMORY_PROPERTY_HOST_CACHED_BIT : 0));
	VK(vkAllocateMemory(rtDevice, &alloc, NULL, &b.memory));
	VK(vkBindBufferMemory(rtDevice, b.buffer, b.memory, 0));
	address.buffer = b.buffer;
	b.address = vkGetBufferDeviceAddress(rtDevice, &address);
	{
		kept_t k = { 0 };

		k.buffer = b.buffer;
		k.memory = b.memory;
		Keep(k);
	}
	return b;
}

static void DestroyBuffer(buffer_t *b) {
	uint32_t i;

	for (i = 0; i < numKept; i++)
		if (kept[i].buffer == b->buffer) {
			kept[i] = kept[--numKept];
			break;
		}
	vkDestroyBuffer(rtDevice, b->buffer, NULL);
	vkFreeMemory(rtDevice, b->memory, NULL);
}

void RT_Begin(void) {
	VkCommandBufferBeginInfo begin = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };

	VK(vkResetCommandBuffer(rtCmd, 0));
	VK(vkBeginCommandBuffer(rtCmd, &begin));
}

void RT_SubmitAndWait(VkSemaphore wait, VkSemaphore signal) {
	VkSubmitInfo submit = { VK_STRUCTURE_TYPE_SUBMIT_INFO };
	VkPipelineStageFlags stage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;

	VK(vkEndCommandBuffer(rtCmd));
	submit.commandBufferCount = 1;
	submit.pCommandBuffers = &rtCmd;
	if (wait) {
		submit.waitSemaphoreCount = 1;
		submit.pWaitSemaphores = &wait;
		submit.pWaitDstStageMask = &stage;
	}
	if (signal) {
		submit.signalSemaphoreCount = 1;
		submit.pSignalSemaphores = &signal;
	}
	VK(vkQueueSubmit(rtQueue, 1, &submit, fence));
	VK(vkWaitForFences(rtDevice, 1, &fence, VK_TRUE, UINT64_MAX));
	VK(vkResetFences(rtDevice, 1, &fence));
}

// A buffer in video memory holding a copy of data
static buffer_t UploadRoom(const void *data, VkDeviceSize size, VkDeviceSize room, VkBufferUsageFlags usage);

static buffer_t Upload(const void *data, VkDeviceSize size, VkBufferUsageFlags usage) {
	return UploadRoom(data, size, 0, usage);
}

static buffer_t UploadRoom(const void *data, VkDeviceSize size, VkDeviceSize room, VkBufferUsageFlags usage) {
	buffer_t staging = CreateBuffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 1);
	buffer_t b = CreateBuffer(size + room, usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT, 0);
	VkBufferCopy copy = { 0, 0, 0 };
	void *mapped;

	VK(vkMapMemory(rtDevice, staging.memory, 0, VK_WHOLE_SIZE, 0, &mapped));
	if (size)
		memcpy(mapped, data, (size_t)size);
	vkUnmapMemory(rtDevice, staging.memory);
	copy.size = staging.size;
	RT_Begin();
	vkCmdCopyBuffer(rtCmd, staging.buffer, b.buffer, 1, &copy);
	RT_SubmitAndWait(VK_NULL_HANDLE, VK_NULL_HANDLE);
	DestroyBuffer(&staging);
	return b;
}

void RT_Barrier(VkImage image, VkImageLayout from, VkImageLayout to) {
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
	vkCmdPipelineBarrier(rtCmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
		0, 0, NULL, 0, NULL, 1, &barrier);
}

static rtImage_t CreateImage(VkFormat format, uint32_t width, uint32_t height, uint32_t layers,
		VkImageUsageFlags usage, const void *data, VkDeviceSize size) {
	VkImageCreateInfo info = { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
	VkImageViewCreateInfo view = { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
	VkMemoryAllocateInfo alloc = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
	VkMemoryRequirements need;
	VkDeviceMemory memory;
	rtImage_t image;

	info.imageType = VK_IMAGE_TYPE_2D;
	info.format = format;
	info.extent.width = width;
	info.extent.height = height;
	info.extent.depth = 1;
	info.mipLevels = 1;
	info.arrayLayers = layers;
	info.samples = VK_SAMPLE_COUNT_1_BIT;
	info.usage = usage | (data ? VK_IMAGE_USAGE_TRANSFER_DST_BIT : 0);
	VK(vkCreateImage(rtDevice, &info, NULL, &image.image));
	vkGetImageMemoryRequirements(rtDevice, image.image, &need);
	alloc.allocationSize = need.size;
	alloc.memoryTypeIndex = MemoryType(need.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	VK(vkAllocateMemory(rtDevice, &alloc, NULL, &memory));
	VK(vkBindImageMemory(rtDevice, image.image, memory, 0));

	view.image = image.image;
	view.viewType = layers > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D;
	view.format = format;
	view.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	view.subresourceRange.levelCount = 1;
	view.subresourceRange.layerCount = layers;
	VK(vkCreateImageView(rtDevice, &view, NULL, &image.view));
	image.memory = memory;
	{
		kept_t k = { 0 };

		k.image = image.image;
		k.view = image.view;
		k.memory = memory;
		Keep(k);
	}

	RT_Begin();
	if (data) {
		buffer_t staging = CreateBuffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 1);
		VkBufferImageCopy copy = { 0 };
		void *mapped;

		VK(vkMapMemory(rtDevice, staging.memory, 0, VK_WHOLE_SIZE, 0, &mapped));
		memcpy(mapped, data, (size_t)size);
		vkUnmapMemory(rtDevice, staging.memory);
		copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		copy.imageSubresource.layerCount = layers;
		copy.imageExtent = info.extent;
		RT_Barrier(image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
		vkCmdCopyBufferToImage(rtCmd, staging.buffer, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
		RT_Barrier(image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
		RT_SubmitAndWait(VK_NULL_HANDLE, VK_NULL_HANDLE);
		DestroyBuffer(&staging);
	} else {
		RT_Barrier(image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
		RT_SubmitAndWait(VK_NULL_HANDLE, VK_NULL_HANDLE);
	}
	return image;
}

/* ------------------------------------------------------------------ rtDevice */

void RT_CreateInstance(const char *const *extensions, uint32_t count, int validate) {
	VkApplicationInfo app = { VK_STRUCTURE_TYPE_APPLICATION_INFO };
	VkInstanceCreateInfo info = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO };
	const char *layer = "VK_LAYER_KHRONOS_validation";

#define LOAD_GLOBAL(name) name = (PFN_##name)vkGetInstanceProcAddr(NULL, #name);
	GLOBAL_FUNCTIONS(LOAD_GLOBAL)

	app.apiVersion = VK_API_VERSION_1_2;
	info.pApplicationInfo = &app;
	info.enabledExtensionCount = count;
	info.ppEnabledExtensionNames = extensions;
	if (validate) {
		info.enabledLayerCount = 1;
		info.ppEnabledLayerNames = &layer;
	}
	VK(vkCreateInstance(&info, NULL, &rtInstance));

#define LOAD_INSTANCE(name) name = (PFN_##name)vkGetInstanceProcAddr(rtInstance, #name);
	INSTANCE_FUNCTIONS(LOAD_INSTANCE)
	RT_SURFACE_FUNCTIONS(LOAD_INSTANCE)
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

void RT_CreateDevice(VkSurfaceKHR surface) {
	const char *extensions[] = {
		VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME, VK_KHR_RAY_QUERY_EXTENSION_NAME,
		VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME, VK_KHR_SWAPCHAIN_EXTENSION_NAME
	};
	VkPhysicalDevice gpus[8];
	uint32_t count = 8, i, f;
	int best = -1;

	vkEnumeratePhysicalDevices(rtInstance, &count, gpus);
	for (i = 0; i < count; i++) {
		VkPhysicalDeviceProperties props;
		VkQueueFamilyProperties families[16];
		uint32_t numFamilies = 16;
		int score;

		vkGetPhysicalDeviceProperties(gpus[i], &props);
		Printf("GPU %u: %s, ray queries: %s\n", i, props.deviceName,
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
				rtPhysical = gpus[i];
				queueFamily = f;
			}
		}
	}
	if (best < 0)
		RT_Fail("no graphics card here supports Vulkan ray queries");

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
		VK(vkCreateDevice(rtPhysical, &info, NULL, &rtDevice));
		vkGetPhysicalDeviceProperties(rtPhysical, &props);
		Printf("using %s\n", props.deviceName);
	}

#define LOAD_DEVICE(name) name = (PFN_##name)vkGetDeviceProcAddr(rtDevice, #name);
	DEVICE_FUNCTIONS(LOAD_DEVICE)
	RT_SWAPCHAIN_FUNCTIONS(LOAD_DEVICE)
	RT_SHARED_FUNCTIONS(LOAD_DEVICE)
	vkGetDeviceQueue(rtDevice, queueFamily, 0, &rtQueue);

	{
		VkCommandPoolCreateInfo pool = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO };
		VkCommandBufferAllocateInfo alloc = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
		VkFenceCreateInfo fenceInfo = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };

		pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
		pool.queueFamilyIndex = queueFamily;
		VK(vkCreateCommandPool(rtDevice, &pool, NULL, &commandPool));
		alloc.commandPool = commandPool;
		alloc.commandBufferCount = 1;
		VK(vkAllocateCommandBuffers(rtDevice, &alloc, &rtCmd));
		VK(vkCreateFence(rtDevice, &fenceInfo, NULL, &fence));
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
	vkGetAccelerationStructureBuildSizesKHR(rtDevice, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
		&build, &primitives, &sizes);

	storage = CreateBuffer(sizes.accelerationStructureSize, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR, 0);
	// over-allocate so the start can be rounded up to any scratch alignment in use
	scratch = CreateBuffer(sizes.buildScratchSize + 256, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, 0);
	info.buffer = storage.buffer;
	info.size = sizes.accelerationStructureSize;
	info.type = type;
	VK(vkCreateAccelerationStructureKHR(rtDevice, &info, NULL, &structure));
	{
		kept_t k = { 0 };

		k.structure = structure;
		Keep(k);
	}

	build.dstAccelerationStructure = structure;
	build.scratchData.deviceAddress = (scratch.address + 255) & ~(VkDeviceAddress)255;
	range.primitiveCount = primitives;
	RT_Begin();
	vkCmdBuildAccelerationStructuresKHR(rtCmd, 1, &build, &ranges);
	RT_SubmitAndWait(VK_NULL_HANDLE, VK_NULL_HANDLE);
	DestroyBuffer(&scratch);
	return structure;
}

// A structure that is built again each frame
typedef struct {
	VkAccelerationStructureKHR structure;
	buffer_t scratch;
	VkDeviceAddress address;
} remade_t;

static void Remade(remade_t *r, VkAccelerationStructureTypeKHR type,
		const VkAccelerationStructureGeometryKHR *geometry, uint32_t most) {
	VkAccelerationStructureBuildGeometryInfoKHR build = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR };
	VkAccelerationStructureBuildSizesInfoKHR sizes = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR };
	VkAccelerationStructureCreateInfoKHR info = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR };
	VkAccelerationStructureDeviceAddressInfoKHR address = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR };
	buffer_t storage;

	build.type = type;
	build.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR;
	build.geometryCount = 1;
	build.pGeometries = geometry;
	vkGetAccelerationStructureBuildSizesKHR(rtDevice, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
		&build, &most, &sizes);
	storage = CreateBuffer(sizes.accelerationStructureSize, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR, 0);
	r->scratch = CreateBuffer(sizes.buildScratchSize + 256, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, 0);
	info.buffer = storage.buffer;
	info.size = sizes.accelerationStructureSize;
	info.type = type;
	VK(vkCreateAccelerationStructureKHR(rtDevice, &info, NULL, &r->structure));
	{
		kept_t k = { 0 };

		k.structure = r->structure;
		Keep(k);
	}
	address.accelerationStructure = r->structure;
	r->address = vkGetAccelerationStructureDeviceAddressKHR(rtDevice, &address);
}

// Records the build into rtCmd
static void Rebuild(const remade_t *r, VkAccelerationStructureTypeKHR type,
		const VkAccelerationStructureGeometryKHR *geometry, uint32_t primitives) {
	VkAccelerationStructureBuildGeometryInfoKHR build = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR };
	VkAccelerationStructureBuildRangeInfoKHR range = { 0 };
	const VkAccelerationStructureBuildRangeInfoKHR *ranges = &range;

	build.type = type;
	build.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR;
	build.geometryCount = 1;
	build.pGeometries = geometry;
	build.dstAccelerationStructure = r->structure;
	build.scratchData.deviceAddress = (r->scratch.address + 255) & ~(VkDeviceAddress)255;
	range.primitiveCount = primitives;
	vkCmdBuildAccelerationStructuresKHR(rtCmd, 1, &build, &ranges);
}

// What the host writes for the moving triangles, and the structures made from it
static struct {
	int enabled;
	uint32_t firstVert, firstTri, numVerts, count[5], numStatic;
	buffer_t verts, indices, triangles, materials, instances;
	unsigned char *vertData, *indexData, *triangleData, *materialData;
	VkAccelerationStructureInstanceKHR *instanceData;
	remade_t bottom[5], top;
} moving;

typedef struct {
	buffer_t verts, indices, triangles, materials, lamps, meter;
	rtImage_t lightmaps, *textures;
	VkAccelerationStructureKHR top;
} gpuScene_t;

// Triangles are grouped: solid, then with holes, then blended. Each group is one rtInstance.
static int Group(const rtScene_t *s, uint32_t tri) {
	uint32_t material, flags;

	memcpy(&material, s->triangles + tri * 8, 4);
	memcpy(&flags, s->materials + material * 8 + 4, 4);
	return tri >= s->numOpaque ? 2 : flags & 7 ? 1 : 0;
}

static int32_t *meter;		// the shader's Meter block
static unsigned char *lampData, *flashData;

// Reads and clears the brightness of the picture just drawn
float RT_TakeAverage(void) {
	const float average = meter[1] ? expf(meter[0] / 256.0f / meter[1]) : RT_EXPOSURE_REFERENCE;

	meter[0] = meter[1] = 0;
	return average;
}

static VkAccelerationStructureGeometryKHR InstanceGeometry(VkDeviceAddress list) {
	VkAccelerationStructureGeometryKHR geometry = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR };

	geometry.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
	geometry.geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
	geometry.geometry.instances.data.deviceAddress = list;
	return geometry;
}

// The moving triangles of one group: solid, with holes, or the weapon's
static VkAccelerationStructureGeometryKHR MovingGeometry(const gpuScene_t *g, int group) {
	VkAccelerationStructureGeometryKHR geometry = { VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR };
	VkAccelerationStructureGeometryTrianglesDataKHR *t = &geometry.geometry.triangles;
	uint32_t first = moving.firstTri;
	int i;

	for (i = 0; i < group; i++)
		first += moving.count[i];
	geometry.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
	geometry.flags = group == 0 ? VK_GEOMETRY_OPAQUE_BIT_KHR : VK_GEOMETRY_NO_DUPLICATE_ANY_HIT_INVOCATION_BIT_KHR;
	t->sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
	t->vertexFormat = VK_FORMAT_R32G32B32_SFLOAT;
	t->vertexData.deviceAddress = g->verts.address;
	t->vertexStride = 32;
	t->maxVertex = moving.firstVert + RT_MOVING_VERTS - 1;
	t->indexType = VK_INDEX_TYPE_UINT32;
	t->indexData.deviceAddress = g->indices.address + (VkDeviceSize)first * 12;
	return geometry;
}

static void UploadScene(const rtScene_t *s, gpuScene_t *g) {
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

	memset(&moving, 0, sizeof(moving));
	moving.enabled = s->moving;
	moving.firstVert = s->numVerts;
	moving.firstTri = numTris;
	g->verts = UploadRoom(s->verts, (VkDeviceSize)s->numVerts * 32,
		s->moving ? (VkDeviceSize)RT_MOVING_VERTS * 32 : 0, input);
	g->indices = UploadRoom(indices, (VkDeviceSize)numTris * 12,
		s->moving ? (VkDeviceSize)RT_MOVING_TRIS * 12 : 0, input);
	g->triangles = UploadRoom(triangles, (VkDeviceSize)numTris * 8,
		s->moving ? (VkDeviceSize)RT_MOVING_TRIS * 8 : 0, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
	if (s->moving) {
		// the host adds materials as it meets them, so this one stays where it can write
		g->materials = CreateBuffer((VkDeviceSize)RT_MAX_MATERIALS * 8, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, 1);
		VK(vkMapMemory(rtDevice, g->materials.memory, 0, VK_WHOLE_SIZE, 0, (void **)&moving.materialData));
		memcpy(moving.materialData, s->materials, (size_t)s->numMaterials * 8);
	} else {
		g->materials = Upload(s->materials, (VkDeviceSize)s->numMaterials * 8, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
	}
	{	// the map's lamps, then how many flashes there are, then the flashes
		const size_t size = (size_t)(s->numLamps + 1 + RT_MAX_FLASHES) * 32;

		g->lamps = CreateBuffer(size, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, 1);
		VK(vkMapMemory(rtDevice, g->lamps.memory, 0, VK_WHOLE_SIZE, 0, (void **)&lampData));
		memset(lampData, 0, size);
		if (s->numLamps)
			memcpy(lampData, s->lamps, (size_t)s->numLamps * 32);
		flashData = lampData + (size_t)s->numLamps * 32;
	}
	free(indices);
	free(triangles);
	// read back by the host every frame
	g->meter = CreateBuffer(8, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, 1);
	VK(vkMapMemory(rtDevice, g->meter.memory, 0, VK_WHOLE_SIZE, 0, (void **)&meter));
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
		in->accelerationStructureReference = vkGetAccelerationStructureDeviceAddressKHR(rtDevice, &address);
	}
	if (!numInstances)
		RT_Fail("the scene has no triangles");

	if (s->moving) {
		const VkBufferUsageFlags build = VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR;
		VkAccelerationStructureGeometryKHR geometry;

		moving.verts = CreateBuffer((VkDeviceSize)RT_MOVING_VERTS * 32, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 1);
		moving.indices = CreateBuffer((VkDeviceSize)RT_MOVING_TRIS * 12, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 1);
		moving.triangles = CreateBuffer((VkDeviceSize)RT_MOVING_TRIS * 8, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 1);
		moving.instances = CreateBuffer(8 * sizeof(instances[0]), build, 1);
		VK(vkMapMemory(rtDevice, moving.verts.memory, 0, VK_WHOLE_SIZE, 0, (void **)&moving.vertData));
		VK(vkMapMemory(rtDevice, moving.indices.memory, 0, VK_WHOLE_SIZE, 0, (void **)&moving.indexData));
		VK(vkMapMemory(rtDevice, moving.triangles.memory, 0, VK_WHOLE_SIZE, 0, (void **)&moving.triangleData));
		VK(vkMapMemory(rtDevice, moving.instances.memory, 0, VK_WHOLE_SIZE, 0, (void **)&moving.instanceData));
		moving.numStatic = numInstances;
		memcpy(moving.instanceData, instances, numInstances * sizeof(instances[0]));

		for (group = 0; group < 5; group++) {
			geometry = MovingGeometry(g, group);
			Remade(&moving.bottom[group], VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
				&geometry, RT_MOVING_TRIS);
		}
		geometry = InstanceGeometry(moving.instances.address);
		Remade(&moving.top, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR, &geometry, 8);
		g->top = moving.top.structure;
		RT_Begin();
		Rebuild(&moving.top, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR, &geometry, numInstances);
		RT_SubmitAndWait(VK_NULL_HANDLE, VK_NULL_HANDLE);
	} else {
		VkAccelerationStructureGeometryKHR geometry = InstanceGeometry(0);
		buffer_t list = Upload(instances, (VkDeviceSize)numInstances * sizeof(instances[0]),
			VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR);

		geometry.geometry.instances.data.deviceAddress = list.address;
		g->top = BuildStructure(VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR, &geometry, numInstances);
		DestroyBuffer(&list);
	}

	{
		const size_t texels = (size_t)RT_LIGHTMAP_SIZE * RT_LIGHTMAP_SIZE;
		const uint32_t layers = s->numLightmaps ? s->numLightmaps : 1;
		unsigned char *rgba = calloc(texels * 4, layers);
		size_t p;

		for (p = 0; p < texels * s->numLightmaps; p++) {
			memcpy(rgba + p * 4, s->lightmaps + p * 3, 3);
			rgba[p * 4 + 3] = 255;
		}
		// the shader wants an array view even for a single layer
		g->lightmaps = CreateImage(VK_FORMAT_R8G8B8A8_UNORM, RT_LIGHTMAP_SIZE, RT_LIGHTMAP_SIZE,
			layers > 1 ? layers : 2,
			VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, NULL, 0);
		{
			buffer_t staging = CreateBuffer(texels * 4 * layers, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 1);
			VkBufferImageCopy copy = { 0 };
			void *mapped;

			VK(vkMapMemory(rtDevice, staging.memory, 0, VK_WHOLE_SIZE, 0, &mapped));
			memcpy(mapped, rgba, texels * 4 * layers);
			vkUnmapMemory(rtDevice, staging.memory);
			copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			copy.imageSubresource.layerCount = layers;
			copy.imageExtent.width = copy.imageExtent.height = RT_LIGHTMAP_SIZE;
			copy.imageExtent.depth = 1;
			RT_Begin();
			vkCmdCopyBufferToImage(rtCmd, staging.buffer, g->lightmaps.image, VK_IMAGE_LAYOUT_GENERAL, 1, &copy);
			RT_Barrier(g->lightmaps.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
			RT_SubmitAndWait(VK_NULL_HANDLE, VK_NULL_HANDLE);
			DestroyBuffer(&staging);
		}
		free(rgba);
	}

	g->textures = calloc(s->numTextures, sizeof(*g->textures));
	for (i = 0; i < s->numTextures; i++) {
		static const VkFormat formats[] = { VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_BC1_RGBA_UNORM_BLOCK,
			VK_FORMAT_BC2_UNORM_BLOCK, VK_FORMAT_BC3_UNORM_BLOCK };
		const rtTexture_t *t = &s->textures[i];

		if (t->format < 4) {
			g->textures[i] = CreateImage(formats[t->format], t->width, t->height, 1,
				VK_IMAGE_USAGE_SAMPLED_BIT, t->data, t->size);
		} else {
			RT_Fail("unknown texture format");
		}
	}
}

/* ------------------------------------------------------------------ pipeline */


static rtImage_t depthTarget, noisy, albedo, geometry, flash;
static VkPipeline pipeline;
static VkPipelineLayout pipelineLayout;
static VkDescriptorSet set;
static VkDescriptorSetLayout layout;
static VkDescriptorPool pool;
static VkShaderModule module;
static VkSampler samplers[2];

static void CreatePipeline(const rtScene_t *s, const gpuScene_t *g) {
	static const VkDescriptorType types[14] = {
		VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
		VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
		VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
		VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
		VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
		VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER
	};
	VkDescriptorSetLayoutBinding bindings[14] = { { 0 } };
	VkDescriptorBindingFlags bindingFlags[14] = { 0 };
	VkDescriptorSetLayoutBindingFlagsCreateInfo flagsInfo = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO };
	VkDescriptorSetLayoutCreateInfo layoutInfo = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
	VkPipelineLayoutCreateInfo pipelineLayoutInfo = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
	VkShaderModuleCreateInfo moduleInfo = { VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
	VkComputePipelineCreateInfo pipelineInfo = { VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO };
	VkDescriptorPoolSize poolSizes[14];
	VkDescriptorPoolCreateInfo poolInfo = { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
	VkDescriptorSetVariableDescriptorCountAllocateInfo variable = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_VARIABLE_DESCRIPTOR_COUNT_ALLOCATE_INFO };
	VkDescriptorSetAllocateInfo allocInfo = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
	VkSamplerCreateInfo samplerInfo = { VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
	VkPushConstantRange range = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(rtPush_t) };
		VkWriteDescriptorSetAccelerationStructureKHR structureWrite = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR };
	VkWriteDescriptorSet write;
	const buffer_t *buffers[5];
	const uint32_t numSlots = s->moving && s->numTextures < RT_MAX_TEXTURES ? RT_MAX_TEXTURES : s->numTextures;
	uint32_t i;

	samplers[0] = samplers[1] = VK_NULL_HANDLE;
	samplerInfo.magFilter = samplerInfo.minFilter = VK_FILTER_LINEAR;
	VK(vkCreateSampler(rtDevice, &samplerInfo, NULL, &samplers[0]));
	samplerInfo.addressModeU = samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	VK(vkCreateSampler(rtDevice, &samplerInfo, NULL, &samplers[1]));

	for (i = 0; i < 14; i++) {
		bindings[i].binding = i;
		bindings[i].descriptorType = types[i];
		bindings[i].descriptorCount = i == 13 ? numSlots : 1;
		bindings[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
		poolSizes[i].type = types[i];
		poolSizes[i].descriptorCount = bindings[i].descriptorCount;
	}
	bindingFlags[13] = VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT;
	flagsInfo.bindingCount = 14;
	flagsInfo.pBindingFlags = bindingFlags;
	layoutInfo.pNext = &flagsInfo;
	layoutInfo.bindingCount = 14;
	layoutInfo.pBindings = bindings;
	VK(vkCreateDescriptorSetLayout(rtDevice, &layoutInfo, NULL, &layout));

	pipelineLayoutInfo.setLayoutCount = 1;
	pipelineLayoutInfo.pSetLayouts = &layout;
	pipelineLayoutInfo.pushConstantRangeCount = 1;
	pipelineLayoutInfo.pPushConstantRanges = &range;
	VK(vkCreatePipelineLayout(rtDevice, &pipelineLayoutInfo, NULL, &pipelineLayout));

	moduleInfo.codeSize = sizeof(rt_world_spv);
	moduleInfo.pCode = rt_world_spv;
	VK(vkCreateShaderModule(rtDevice, &moduleInfo, NULL, &module));
	pipelineInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	pipelineInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
	pipelineInfo.stage.module = module;
	pipelineInfo.stage.pName = "main";
	pipelineInfo.layout = pipelineLayout;
	VK(vkCreateComputePipelines(rtDevice, VK_NULL_HANDLE, 1, &pipelineInfo, NULL, &pipeline));

	poolInfo.maxSets = 1;
	poolInfo.poolSizeCount = 14;
	poolInfo.pPoolSizes = poolSizes;
	VK(vkCreateDescriptorPool(rtDevice, &poolInfo, NULL, &pool));
	variable.descriptorSetCount = 1;
	variable.pDescriptorCounts = &numSlots;
	allocInfo.pNext = &variable;
	allocInfo.descriptorPool = pool;
	allocInfo.descriptorSetCount = 1;
	allocInfo.pSetLayouts = &layout;
	VK(vkAllocateDescriptorSets(rtDevice, &allocInfo, &set));

	buffers[0] = &g->verts;
	buffers[1] = &g->indices;
	buffers[2] = &g->triangles;
	buffers[3] = &g->materials;
	buffers[4] = &g->lamps;
	for (i = 0; i < 13 + numSlots; i++) {
		VkDescriptorBufferInfo bufferInfo = { 0, 0, VK_WHOLE_SIZE };
		VkDescriptorImageInfo imageInfo = { 0 };

		memset(&write, 0, sizeof(write));
		write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		write.dstSet = set;
		write.dstBinding = i < 13 ? i : 13;
		write.dstArrayElement = i < 13 ? 0 : i - 13;
		write.descriptorCount = 1;
		write.descriptorType = types[write.dstBinding];
		if (i == 9)
			continue;		// not used
		if (i == 0) {
			structureWrite.accelerationStructureCount = 1;
			structureWrite.pAccelerationStructures = &g->top;
			write.pNext = &structureWrite;
		} else if (i == 1 || i == 2 || i == 11 || i == 12) {
			imageInfo.imageView = i == 1 ? noisy.view : i == 2 ? flash.view : i == 11 ? albedo.view : geometry.view;
			imageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
			write.pImageInfo = &imageInfo;
		} else if (i <= 7) {
			bufferInfo.buffer = buffers[i - 3]->buffer;
			write.pBufferInfo = &bufferInfo;
		} else if (i == 10) {
			imageInfo.imageView = depthTarget.view;
			imageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
			write.pImageInfo = &imageInfo;
		} else {
			imageInfo.sampler = i == 8 ? samplers[1] : samplers[0];
			imageInfo.imageView = i == 8 ? g->lightmaps.view : g->textures[i - 13 < s->numTextures ? i - 13 : 0].view;
			imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			write.pImageInfo = &imageInfo;
		}
		vkUpdateDescriptorSets(rtDevice, 1, &write, 0, NULL);
	}
}

static uint32_t traceWidth, traceHeight;
static uint32_t numTextures, numMaterials;
static gpuScene_t *loaded;

static void Between(void) {
	VkMemoryBarrier barrier = { VK_STRUCTURE_TYPE_MEMORY_BARRIER };

	barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
	barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT | VK_ACCESS_HOST_READ_BIT;
	vkCmdPipelineBarrier(rtCmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
		VK_PIPELINE_STAGE_ALL_COMMANDS_BIT | VK_PIPELINE_STAGE_HOST_BIT,
		0, 1, &barrier, 0, NULL, 0, NULL);
}

/* ------------------------------------------------------------------ denoiser */

#define DENOISE_IMAGES 9

typedef struct {
	float origin[4], forward[4], right[4], up[4];
} camera_t;

typedef struct {
	int32_t pass, flags;
	float exposure, hour;
} denoisePush_t;

static VkPipeline denoisePipeline;
static VkPipelineLayout denoiseLayout;
static VkDescriptorSetLayout denoiseSetLayout;
static VkDescriptorPool denoisePool;
static VkDescriptorSet denoiseSet;
static VkShaderModule denoiseModule;
static buffer_t cameraBuffer;
static camera_t *cameras;		// now, last
static rtPush_t previous;
static uint32_t framesTraced;
static int haveLast;

static void CreateDenoiser(const gpuScene_t *g, const rtImage_t *images) {
	VkDescriptorSetLayoutBinding bindings[DENOISE_IMAGES + 2] = { { 0 } };
	VkDescriptorSetLayoutCreateInfo layoutInfo = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
	VkPipelineLayoutCreateInfo pipelineLayoutInfo = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
	VkPushConstantRange range = { VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(denoisePush_t) };
	VkShaderModuleCreateInfo moduleInfo = { VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
	VkComputePipelineCreateInfo pipelineInfo = { VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO };
	VkDescriptorPoolSize sizes[2] = { { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, DENOISE_IMAGES },
		{ VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2 } };
	VkDescriptorPoolCreateInfo poolInfo = { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
	VkDescriptorSetAllocateInfo allocInfo = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
	uint32_t i;

	cameraBuffer = CreateBuffer(2 * sizeof(camera_t), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, 1);
	VK(vkMapMemory(rtDevice, cameraBuffer.memory, 0, VK_WHOLE_SIZE, 0, (void **)&cameras));
	haveLast = 0;

	for (i = 0; i < DENOISE_IMAGES + 2; i++) {
		bindings[i].binding = i;
		bindings[i].descriptorType = i < DENOISE_IMAGES ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE
			: VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
		bindings[i].descriptorCount = 1;
		bindings[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
	}
	layoutInfo.bindingCount = DENOISE_IMAGES + 2;
	layoutInfo.pBindings = bindings;
	VK(vkCreateDescriptorSetLayout(rtDevice, &layoutInfo, NULL, &denoiseSetLayout));
	pipelineLayoutInfo.setLayoutCount = 1;
	pipelineLayoutInfo.pSetLayouts = &denoiseSetLayout;
	pipelineLayoutInfo.pushConstantRangeCount = 1;
	pipelineLayoutInfo.pPushConstantRanges = &range;
	VK(vkCreatePipelineLayout(rtDevice, &pipelineLayoutInfo, NULL, &denoiseLayout));
	moduleInfo.codeSize = sizeof(rt_denoise_spv);
	moduleInfo.pCode = rt_denoise_spv;
	VK(vkCreateShaderModule(rtDevice, &moduleInfo, NULL, &denoiseModule));
	pipelineInfo.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	pipelineInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
	pipelineInfo.stage.module = denoiseModule;
	pipelineInfo.stage.pName = "main";
	pipelineInfo.layout = denoiseLayout;
	VK(vkCreateComputePipelines(rtDevice, VK_NULL_HANDLE, 1, &pipelineInfo, NULL, &denoisePipeline));

	poolInfo.maxSets = 1;
	poolInfo.poolSizeCount = 2;
	poolInfo.pPoolSizes = sizes;
	VK(vkCreateDescriptorPool(rtDevice, &poolInfo, NULL, &denoisePool));
	allocInfo.descriptorPool = denoisePool;
	allocInfo.descriptorSetCount = 1;
	allocInfo.pSetLayouts = &denoiseSetLayout;
	VK(vkAllocateDescriptorSets(rtDevice, &allocInfo, &denoiseSet));

	for (i = 0; i < DENOISE_IMAGES + 2; i++) {
		VkWriteDescriptorSet write = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
		VkDescriptorImageInfo imageInfo = { 0 };
		VkDescriptorBufferInfo bufferInfo = { 0, 0, VK_WHOLE_SIZE };

		write.dstSet = denoiseSet;
		write.dstBinding = i;
		write.descriptorCount = 1;
		write.descriptorType = bindings[i].descriptorType;
		if (i < DENOISE_IMAGES) {
			imageInfo.imageView = images[i].view;
			imageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
			write.pImageInfo = &imageInfo;
		} else {
			bufferInfo.buffer = i == DENOISE_IMAGES ? g->meter.buffer : cameraBuffer.buffer;
			write.pBufferInfo = &bufferInfo;
		}
		vkUpdateDescriptorSets(rtDevice, 1, &write, 0, NULL);
	}
}

// Whether the last frame's light still holds: only the camera may have changed
static int SameLight(const rtPush_t *a, const rtPush_t *b) {
	const int snow = (int)((a->flags >> FLAG_SNOW_SHIFT) & 0xFF) - (int)((b->flags >> FLAG_SNOW_SHIFT) & 0xFF);

	return !memcmp(a->sunDir, b->sunDir, 3 * sizeof(float)) &&
		RT_NearLight(a->sunColour, b->sunColour, 3) &&
		RT_NearLight(a->skyColour, b->skyColour, 3) && snow >= -4 && snow <= 4 &&
		a->up[3] == b->up[3] && a->mode == b->mode && (a->flags & 0xFF) == (b->flags & 0xFF);
}

uint32_t RT_AddTexture(const rtTexture_t *t) {
	VkWriteDescriptorSet write = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
	VkDescriptorImageInfo info = { 0 };
	rtImage_t image;

	if (!moving.enabled || numTextures >= RT_MAX_TEXTURES || t->format != 0)
		return 0;
	image = CreateImage(VK_FORMAT_R8G8B8A8_UNORM, t->width, t->height, 1,
		VK_IMAGE_USAGE_SAMPLED_BIT, t->data, t->size);
	info.sampler = samplers[0];
	info.imageView = image.view;
	info.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	write.dstSet = set;
	write.dstBinding = 13;
	write.dstArrayElement = numTextures;
	write.descriptorCount = 1;
	write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
	write.pImageInfo = &info;
	vkUpdateDescriptorSets(rtDevice, 1, &write, 0, NULL);
	return numTextures++;
}

uint32_t RT_AddMaterial(uint32_t texture, uint32_t flags) {
	uint32_t material[2];

	if (!moving.enabled || numMaterials >= RT_MAX_MATERIALS)
		return 0;
	material[0] = texture;
	material[1] = flags;
	memcpy(moving.materialData + numMaterials * 8, material, 8);
	return numMaterials++;
}

void RT_SetMoving(const void *verts, uint32_t numVerts, const uint32_t *indices,
		const uint32_t *triangles, const uint32_t count[5]) {
	const uint32_t numTris = count[0] + count[1] + count[2] + count[3] + count[4];
	uint32_t *out = (uint32_t *)moving.indexData, i;

	if (!moving.enabled || numVerts > RT_MOVING_VERTS || numTris > RT_MOVING_TRIS)
		return;
	memcpy(moving.vertData, verts, (size_t)numVerts * 32);
	for (i = 0; i < numTris * 3; i++)
		out[i] = indices[i] + moving.firstVert;
	memcpy(moving.triangleData, triangles, (size_t)numTris * 8);
	moving.numVerts = numVerts;
	memcpy(moving.count, count, sizeof(moving.count));
}

void RT_SetFlashes(const float *flashes, uint32_t count) {
	const float header[8] = { (float)(count > RT_MAX_FLASHES ? RT_MAX_FLASHES : count) };

	if (!flashData)
		return;
	memcpy(flashData, header, sizeof(header));
	if (count)
		memcpy(flashData + 32, flashes, (size_t)header[0] * 32);
}

// Copies the moving triangles in behind the scene's and builds what holds them
static void RecordMoving(void) {
	const uint32_t numTris = moving.count[0] + moving.count[1] + moving.count[2] + moving.count[3] +
		moving.count[4];
	VkMemoryBarrier barrier = { VK_STRUCTURE_TYPE_MEMORY_BARRIER };
	VkAccelerationStructureGeometryKHR geometry;
	uint32_t numInstances = moving.numStatic, first = moving.firstTri;
	int group;

	barrier.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
	barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
#define WAIT() vkCmdPipelineBarrier(rtCmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, \
		VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1, &barrier, 0, NULL, 0, NULL)
	if (numTris) {
		VkBufferCopy copy = { 0, 0, 0 };

		copy.dstOffset = (VkDeviceSize)moving.firstVert * 32;
		copy.size = (VkDeviceSize)moving.numVerts * 32;
		vkCmdCopyBuffer(rtCmd, moving.verts.buffer, loaded->verts.buffer, 1, &copy);
		copy.dstOffset = (VkDeviceSize)moving.firstTri * 12;
		copy.size = (VkDeviceSize)numTris * 12;
		vkCmdCopyBuffer(rtCmd, moving.indices.buffer, loaded->indices.buffer, 1, &copy);
		copy.dstOffset = (VkDeviceSize)moving.firstTri * 8;
		copy.size = (VkDeviceSize)numTris * 8;
		vkCmdCopyBuffer(rtCmd, moving.triangles.buffer, loaded->triangles.buffer, 1, &copy);
		WAIT();
	}
	for (group = 0; group < 5; group++) {
		VkAccelerationStructureInstanceKHR *in = &moving.instanceData[numInstances];

		if (!moving.count[group])
			continue;
		geometry = MovingGeometry(loaded, group);
		Rebuild(&moving.bottom[group], VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
			&geometry, moving.count[group]);
		memset(in, 0, sizeof(*in));
		in->transform.matrix[0][0] = in->transform.matrix[1][1] = in->transform.matrix[2][2] = 1;
		in->instanceCustomIndex = first;
		in->mask = group == 4 ? 2 : group == 3 ? 8 : group == 2 ? 4 : 1;
		in->flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
		in->accelerationStructureReference = moving.bottom[group].address;
		numInstances++;
		first += moving.count[group];
	}
	WAIT();
	geometry = InstanceGeometry(moving.instances.address);
	Rebuild(&moving.top, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR, &geometry, numInstances);
	WAIT();
#undef WAIT
}

void RT_Trace(const rtPush_t *host) {
	rtPush_t push = *host;
	denoisePush_t filter;
	int still, pass;

	push.frame = framesTraced++;		// new random rays every frame
	haveLast = haveLast && SameLight(&push, &previous);
	// without the denoiser a moved camera starts again
	still = haveLast && !memcmp(push.origin, previous.origin, sizeof(push.origin)) &&
		!memcmp(push.forward, previous.forward, sizeof(push.forward)) &&
		!memcmp(push.up, previous.up, sizeof(push.up));
	if ((push.flags & FLAG_NO_DENOISE) && !still)
		haveLast = 0;

	// the host waited for the last frame, so nothing is reading these
	memcpy(&cameras[0], push.origin, sizeof(camera_t));		// the first four vectors of the push
	memcpy(&cameras[1], haveLast ? previous.origin : push.origin, sizeof(camera_t));

	if (moving.enabled)
		RecordMoving();
	vkCmdBindPipeline(rtCmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
	vkCmdBindDescriptorSets(rtCmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipelineLayout, 0, 1, &set, 0, NULL);
	vkCmdPushConstants(rtCmd, pipelineLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
	vkCmdDispatch(rtCmd, (traceWidth + 7) / 8, (traceHeight + 7) / 8, 1);
	Between();

	filter.flags = (push.flags & FLAG_NO_DENOISE || push.mode ? 0 : 1) | (haveLast ? 2 : 0) |
		(push.mode ? 0 : 4);
	filter.exposure = push.sunDir[3];
	filter.hour = push.right[3];
	vkCmdBindPipeline(rtCmd, VK_PIPELINE_BIND_POINT_COMPUTE, denoisePipeline);
	vkCmdBindDescriptorSets(rtCmd, VK_PIPELINE_BIND_POINT_COMPUTE, denoiseLayout, 0, 1, &denoiseSet, 0, NULL);
	for (pass = 0; pass < 5; pass++) {
		filter.pass = pass;
		vkCmdPushConstants(rtCmd, denoiseLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(filter), &filter);
		vkCmdDispatch(rtCmd, (traceWidth + 7) / 8, (traceHeight + 7) / 8, 1);
		Between();
	}
	previous = push;
	haveLast = 1;
}

/* ------------------------------------------------------------------ pictures */

static gpuScene_t gpu;
static rtImage_t picture, depth;
static uint32_t width, height, lampCount;
static buffer_t readColour, readDepth;
static unsigned char *colourPixels;
static float *depthPixels;

void RT_Load(const rtScene_t *scene, uint32_t w, uint32_t h) {
	width = w;
	height = h;
	lampCount = scene->numLamps;
	UploadScene(scene, &gpu);
	loaded = &gpu;
	numTextures = scene->numTextures;
	numMaterials = scene->numMaterials;
	picture = CreateImage(VK_FORMAT_R8G8B8A8_UNORM, w, h, 1,
		VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, NULL, 0);
	depth = CreateImage(VK_FORMAT_R32_SFLOAT, w, h, 1,
		VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, NULL, 0);
	noisy = CreateImage(VK_FORMAT_R32G32B32A32_SFLOAT, w, h, 1, VK_IMAGE_USAGE_STORAGE_BIT, NULL, 0);
	albedo = CreateImage(VK_FORMAT_R8G8B8A8_UNORM, w, h, 1, VK_IMAGE_USAGE_STORAGE_BIT, NULL, 0);
	geometry = CreateImage(VK_FORMAT_R32G32B32A32_SFLOAT, w, h, 1, VK_IMAGE_USAGE_STORAGE_BIT, NULL, 0);
	flash = CreateImage(VK_FORMAT_R32G32B32A32_SFLOAT, w, h, 1, VK_IMAGE_USAGE_STORAGE_BIT, NULL, 0);
	depthTarget = depth;
	traceWidth = w;
	traceHeight = h;
	CreatePipeline(scene, &gpu);
	{
		rtImage_t images[DENOISE_IMAGES];
		int i;

		images[0] = noisy;
		images[1] = albedo;
		images[2] = geometry;
		for (i = 3; i < 7; i++)		// last geometry, history and the two the blur swaps
			images[i] = CreateImage(VK_FORMAT_R32G32B32A32_SFLOAT, w, h, 1, VK_IMAGE_USAGE_STORAGE_BIT, NULL, 0);
		images[7] = picture;
		images[8] = flash;
		CreateDenoiser(&gpu, images);
	}
	readColour = CreateBuffer((VkDeviceSize)w * h * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, 2);
	readDepth = CreateBuffer((VkDeviceSize)w * h * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, 2);
	VK(vkMapMemory(rtDevice, readColour.memory, 0, VK_WHOLE_SIZE, 0, (void **)&colourPixels));
	VK(vkMapMemory(rtDevice, readDepth.memory, 0, VK_WHOLE_SIZE, 0, (void **)&depthPixels));
}

rtImage_t RT_Picture(void) {
	return picture;
}

void RT_Render(const rtPush_t *push, unsigned char *rgba, float *far) {
	VkBufferImageCopy copy = { 0 };
	VkMemoryBarrier barrier = { VK_STRUCTURE_TYPE_MEMORY_BARRIER };

	copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	copy.imageSubresource.layerCount = 1;
	copy.imageExtent.width = width;
	copy.imageExtent.height = height;
	copy.imageExtent.depth = 1;
	RT_Begin();
	RT_Trace(push);
	vkCmdCopyImageToBuffer(rtCmd, picture.image, VK_IMAGE_LAYOUT_GENERAL, readColour.buffer, 1, &copy);
	if (far)
		vkCmdCopyImageToBuffer(rtCmd, depth.image, VK_IMAGE_LAYOUT_GENERAL, readDepth.buffer, 1, &copy);
	barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
	barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
	vkCmdPipelineBarrier(rtCmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
		0, 1, &barrier, 0, NULL, 0, NULL);
	RT_SubmitAndWait(VK_NULL_HANDLE, VK_NULL_HANDLE);
	memcpy(rgba, colourPixels, (size_t)width * height * 4);
	if (far)
		memcpy(far, depthPixels, (size_t)width * height * 4);
}

void RT_View(rtPush_t *push, const rtMapSun_t *map, float hour, const float *origin,
		const float *forward, const float *right, const float *up, float tanHalfX, float tanHalfY) {
	rtLighting_t light;
	int i;

	memset(push, 0, sizeof(*push));
	RT_Lighting(map, hour, &light);
	for (i = 0; i < 3; i++) {
		push->origin[i] = origin[i];
		push->forward[i] = forward[i];
		push->right[i] = right[i];
		push->up[i] = up[i];
		push->sunDir[i] = light.dir[i];
		push->sunColour[i] = light.sunColour[i];
		push->skyColour[i] = light.skyColour[i];
	}
	push->origin[3] = tanHalfX;
	push->forward[3] = tanHalfY;
	push->right[3] = -1000;		// no time slider unless the host sets the hour here
	push->up[3] = light.lampScale;
	push->lampCount = lampCount;
}

void RT_Shutdown(void) {
	uint32_t i;

	if (rtDevice) {
		vkDeviceWaitIdle(rtDevice);
		vkDestroyPipeline(rtDevice, denoisePipeline, NULL);
		vkDestroyPipelineLayout(rtDevice, denoiseLayout, NULL);
		vkDestroyDescriptorPool(rtDevice, denoisePool, NULL);
		vkDestroyDescriptorSetLayout(rtDevice, denoiseSetLayout, NULL);
		vkDestroyShaderModule(rtDevice, denoiseModule, NULL);
		vkDestroyPipeline(rtDevice, pipeline, NULL);
		vkDestroyPipelineLayout(rtDevice, pipelineLayout, NULL);
		vkDestroyDescriptorPool(rtDevice, pool, NULL);
		vkDestroyDescriptorSetLayout(rtDevice, layout, NULL);
		vkDestroyShaderModule(rtDevice, module, NULL);
		vkDestroySampler(rtDevice, samplers[0], NULL);
		vkDestroySampler(rtDevice, samplers[1], NULL);
		for (i = 0; i < numKept; i++) {
			if (kept[i].structure)
				vkDestroyAccelerationStructureKHR(rtDevice, kept[i].structure, NULL);
			vkDestroyImageView(rtDevice, kept[i].view, NULL);
			vkDestroyImage(rtDevice, kept[i].image, NULL);
			vkDestroyBuffer(rtDevice, kept[i].buffer, NULL);
			vkFreeMemory(rtDevice, kept[i].memory, NULL);
		}
		vkDestroyFence(rtDevice, fence, NULL);
		vkDestroyCommandPool(rtDevice, commandPool, NULL);
		vkDestroyDevice(rtDevice, NULL);
	}
	if (rtInstance)
		vkDestroyInstance(rtInstance, NULL);
	free(kept);
	free(gpu.textures);
	kept = NULL;
	numKept = maxKept = 0;
	memset(&gpu, 0, sizeof(gpu));
	pipeline = VK_NULL_HANDLE;
	pipelineLayout = VK_NULL_HANDLE;
	pool = VK_NULL_HANDLE;
	layout = VK_NULL_HANDLE;
	module = VK_NULL_HANDLE;
	rtDevice = VK_NULL_HANDLE;
	rtInstance = VK_NULL_HANDLE;
	denoisePipeline = VK_NULL_HANDLE;
	denoiseLayout = VK_NULL_HANDLE;
	denoisePool = VK_NULL_HANDLE;
	denoiseSetLayout = VK_NULL_HANDLE;
	denoiseModule = VK_NULL_HANDLE;
	haveLast = 0;
	memset(&moving, 0, sizeof(moving));
	lampData = flashData = NULL;
}
