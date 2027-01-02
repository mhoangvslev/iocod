// The Vulkan ray tracer: one scene, one compute shader. The host supplies RT_Fail and RT_Print.
#ifndef RT_CORE_H
#define RT_CORE_H

#include <stdint.h>
#include <stddef.h>

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include "rt_sun.h"

#define RT_LIGHTMAP_SIZE 512
#define FLAG_BOUNCE 1
#define FLAG_BUMPS 2
#define FLAG_SPECULAR 4
#define FLAG_OCCLUSION 8
#define FLAG_PARALLAX 16
#define FLAG_NO_DENOISE 32		// off: frames only add up while nothing moves
// bits 8 to 15 of the flags are samples per pixel, 16 to 23 how far snow has come
#define FLAG_SNOW_SHIFT 16

// Must not return
void RT_Fail(const char *what);
void RT_Print(const char *text);

// format: 0 RGBA8, 1 BC1, 2 BC2, 3 BC3
typedef struct {
	uint32_t width, height, format, size;
	const unsigned char *data;
} rtTexture_t;

// The arrays are as docs/ray-tracing-spike.md lays out the scene file
typedef struct {
	uint32_t numVerts, numOpaque, numBlend, numMaterials, numTextures, numLamps, numLightmaps;
	const unsigned char *verts, *indices, *triangles, *materials, *lamps, *lightmaps;
	const rtTexture_t *textures;
	int moving;		// leave room for RT_SetMoving, RT_AddTexture and RT_AddMaterial
} rtScene_t;

#define RT_MOVING_VERTS (1 << 18)
#define RT_MOVING_TRIS (1 << 18)
#define RT_MAX_TEXTURES 2048
#define RT_MAX_MATERIALS 4096
// a moving triangle's lightmap says what it belongs to
#define RT_KIND_MOVING 0xFFFFFFFFu
#define RT_KIND_WEAPON 0xFFFFFFFEu		// the first person weapon: drawn over everything
#define RT_MAX_FLASHES 32

typedef struct {
	float origin[4], forward[4], right[4], up[4];
	float sunDir[4], sunColour[4], skyColour[4];
	uint32_t frame, mode, lampCount, flags;
} rtPush_t;

typedef struct {
	VkImage image;
	VkImageView view;
	VkDeviceMemory memory;
} rtImage_t;

extern VkInstance rtInstance;
extern VkPhysicalDevice rtPhysical;
extern VkDevice rtDevice;
extern VkQueue rtQueue;
extern VkCommandBuffer rtCmd;
extern PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr;

#define RT_SURFACE_FUNCTIONS(X) \
	X(vkGetPhysicalDeviceSurfaceSupportKHR) X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) \
	X(vkGetPhysicalDeviceSurfaceFormatsKHR)
#define RT_SWAPCHAIN_FUNCTIONS(X) \
	X(vkCreateSwapchainKHR) X(vkDestroySwapchainKHR) X(vkGetSwapchainImagesKHR) \
	X(vkAcquireNextImageKHR) X(vkQueuePresentKHR)
#define RT_SHARED_FUNCTIONS(X) \
	X(vkDeviceWaitIdle) X(vkQueueWaitIdle) X(vkCreateSemaphore) X(vkCmdBlitImage)
#define RT_DECLARE(name) extern PFN_##name name;
RT_SURFACE_FUNCTIONS(RT_DECLARE)
RT_SWAPCHAIN_FUNCTIONS(RT_DECLARE)
RT_SHARED_FUNCTIONS(RT_DECLARE)

#define VK(call) do { \
		VkResult r_ = (call); \
		if (r_ != VK_SUCCESS) \
			RT_VulkanError(__FILE__, __LINE__, (int)r_); \
	} while (0)
void RT_VulkanError(const char *file, int line, int result);

// vkGetInstanceProcAddr must be set first. extensions are what a window needs, if there is one.
void RT_CreateInstance(const char *const *extensions, uint32_t count, int validate);
// surface may be VK_NULL_HANDLE
void RT_CreateDevice(VkSurfaceKHR surface);
// Uploads the scene and builds the pipeline for pictures of this size
void RT_Load(const rtScene_t *scene, uint32_t width, uint32_t height);
// Between frames, with moving set. Both return the index to use.
uint32_t RT_AddTexture(const rtTexture_t *texture);
uint32_t RT_AddMaterial(uint32_t texture, uint32_t flags);
// The triangles that move, for the frames traced from now on. verts is laid out as the scene's,
// indices count from its start, triangles holds a material and a kind for each. count is how many
// are solid, with holes, the weapon's, the player's own body (not seen, but it casts shadows and
// bounces light), and marks blended over what they lie on, in that order.
void RT_SetMoving(const void *verts, uint32_t numVerts, const uint32_t *indices,
	const uint32_t *triangles, const uint32_t count[5]);
// The short lived lights of the frames traced from now on, laid out as the scene's lamps. Their
// light has no grain and is not kept from frame to frame.
void RT_SetFlashes(const float *flashes, uint32_t count);
void RT_Begin(void);
void RT_SubmitAndWait(VkSemaphore wait, VkSemaphore signal);
void RT_Barrier(VkImage image, VkImageLayout from, VkImageLayout to);
void RT_Trace(const rtPush_t *push);		// records into rtCmd
float RT_TakeAverage(void);					// brightness of the picture last traced
rtImage_t RT_Picture(void);
// push.frame is the tracer's own to set. Earlier frames are reused while the light and the flags
// stay as they are, wherever the camera goes.
// Traces and waits. rgba gets width * height * 4 bytes; depth, if not NULL, how far along the view
// each pixel's solid surface is, -1 for sky, or -2 minus that distance for the weapon's.
void RT_Render(const rtPush_t *push, unsigned char *rgba, float *depth);
// Fills the push constants for a view along forward, right and up (unit vectors)
void RT_View(rtPush_t *push, const rtMapSun_t *map, float hour, const float *origin,
	const float *forward, const float *right, const float *up, float tanHalfX, float tanHalfY);
// Frees everything, the device and instance too
void RT_Shutdown(void);

#endif
