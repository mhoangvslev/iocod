/*
Ray tracing spike: draws one exported CoD map with Vulkan ray queries and a time of day.
Not part of the game. See docs/ray-tracing-spike.md.

    rtspike <scene.rts> [--hour H] [--pos x y z] [--angles pitch yaw] [--baked] [--no-bounce] [--no-bumps]
            [--no-gloss] [--no-occlusion] [--no-parallax]
            [--size W H] [--shot out.ppm] [--samples N]
            [--spp N] [--walk units] [--no-denoise]
*/
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VK_NO_PROTOTYPES
#include "rt_core.h"
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_vulkan.h>

#include <jpeglib.h>

#define PI 3.14159265f
#define HFOV 80.0f
#define WINDOW_SAMPLES 4		// per displayed frame, against grain

void RT_Fail(const char *what) {
	fprintf(stderr, "rtspike: %s\n", what);
	if (!SDL_getenv("RTSPIKE_NO_BOX"))
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "rtspike", what, NULL);
	exit(1);
}

void RT_Print(const char *text) {
	fputs(text, stdout);
}

/* ------------------------------------------------------------------ scene file */

typedef struct {
	rtScene_t rt;
	float sun[9], spawn[4];
	rtTexture_t *textures;
} scene_t;

static const unsigned char *fileData;
static size_t fileSize, filePos;

static const unsigned char *Take(size_t size) {
	const unsigned char *p = fileData + filePos;

	if (size > fileSize - filePos)
		RT_Fail("the scene file is cut short");
	filePos += size;
	return p;
}

static void LoadScene(const char *path, scene_t *s) {
	uint32_t i;

	fileData = SDL_LoadFile(path, &fileSize);
	if (!fileData)
		RT_Fail("cannot read the scene file");
	if (memcmp(Take(4), "RTS1", 4))
		RT_Fail("not a scene file");
	memcpy(&s->rt.numVerts, Take(7 * 4), 7 * 4);
	memcpy(s->sun, Take(sizeof(s->sun)), sizeof(s->sun));
	memcpy(s->spawn, Take(sizeof(s->spawn)), sizeof(s->spawn));
	s->rt.verts = Take((size_t)s->rt.numVerts * 32);
	s->rt.indices = Take((size_t)(s->rt.numOpaque + s->rt.numBlend) * 12);
	s->rt.triangles = Take((size_t)(s->rt.numOpaque + s->rt.numBlend) * 8);
	s->rt.materials = Take((size_t)s->rt.numMaterials * 8);
	s->rt.lamps = Take((size_t)s->rt.numLamps * 32);
	s->rt.lightmaps = Take((size_t)s->rt.numLightmaps * RT_LIGHTMAP_SIZE * RT_LIGHTMAP_SIZE * 3);
	s->textures = calloc(s->rt.numTextures, sizeof(*s->textures));
	for (i = 0; i < s->rt.numTextures; i++) {
		memcpy(&s->textures[i].width, Take(16), 16);
		s->textures[i].data = Take(s->textures[i].size);
	}
	s->rt.textures = s->textures;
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

/* ------------------------------------------------------------------ view */

typedef struct {
	float pos[3], pitch, yaw, hour;
	int baked, flags;		// FLAG_ bits, as in the shader
} view_t;

static void FillPush(const rtMapSun_t *map, const view_t *v, uint32_t width, uint32_t height,
		rtPush_t *push) {
	const float p = v->pitch * PI / 180, y = v->yaw * PI / 180;
	const float tanX = tanf(HFOV * PI / 360);
	// Quake angles: positive pitch looks down, yaw turns left
	const float forward[3] = { cosf(p) * cosf(y), cosf(p) * sinf(y), -sinf(p) };
	const float right[3] = { sinf(y), -cosf(y), 0 };
	const float up[3] = { sinf(p) * cosf(y), sinf(p) * sinf(y), cosf(p) };

	RT_View(push, map, v->hour, v->pos, forward, right, up, tanX, tanX * height / width);
	push->right[3] = v->hour;
	push->mode = v->baked;
	push->flags = v->flags;
}

static void DecodeJpegTextures(scene_t *s) {
	uint32_t i;

	for (i = 0; i < s->rt.numTextures; i++) {
		rtTexture_t *t = &s->textures[i];

		if (t->format == 4) {
			t->data = DecodeJpeg(t->data, t->size, &t->width, &t->height);
			t->format = 0;
			t->size = t->width * t->height * 4;
		}
	}
}

static void SaveShot(const char *path, const unsigned char *pixels, uint32_t width, uint32_t height) {
	FILE *f;
	uint32_t i;

	f = fopen(path, "wb");
	if (!f)
		RT_Fail("cannot write the screenshot");
	fprintf(f, "P6\n%u %u\n255\n", width, height);
	for (i = 0; i < width * height; i++)
		fwrite(pixels + i * 4, 1, 3, f);
	fclose(f);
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

	VK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(rtPhysical, surface, &caps));
	vkGetPhysicalDeviceSurfaceFormatsKHR(rtPhysical, surface, &count, formats);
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
	VK(vkCreateSwapchainKHR(rtDevice, &info, NULL, &swapchain));
	swapCount = 8;
	VK(vkGetSwapchainImagesKHR(rtDevice, swapchain, &swapCount, swapImages));
}

static void Run(SDL_Window *window, VkSurfaceKHR surface, const rtMapSun_t *map,
		view_t view, rtImage_t picture, uint32_t width, uint32_t height) {
	VkSemaphoreCreateInfo semaphoreInfo = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
	VkSemaphore acquired, drawn;
	rtPush_t push;
	Uint32 before = SDL_GetTicks(), titled = 0;
	uint32_t index, frames = 0;
	float exposure = 0.8f;
	int running = 1, cycle = 0, sliding = 0;

	VK(vkCreateSemaphore(rtDevice, &semaphoreInfo, NULL, &acquired));
	VK(vkCreateSemaphore(rtDevice, &semaphoreInfo, NULL, &drawn));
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
		FillPush(map, &view, width, height, &push);
		push.flags |= WINDOW_SAMPLES << 8;
		exposure += (RT_Exposure(RT_TakeAverage(), push.up[3]) - exposure) * (dt * 3 > 1 ? 1 : dt * 3);
		push.sunDir[3] = exposure;

		result = vkAcquireNextImageKHR(rtDevice, swapchain, UINT64_MAX, acquired, VK_NULL_HANDLE, &index);
		if (result != VK_ERROR_OUT_OF_DATE_KHR) {
			if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
				VK(result);
			RT_Begin();
			RT_Trace(&push);
			RT_Barrier(swapImages[index], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
			blit.srcSubresource.aspectMask = blit.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			blit.srcSubresource.layerCount = blit.dstSubresource.layerCount = 1;
			blit.srcOffsets[1].x = width;
			blit.srcOffsets[1].y = height;
			blit.dstOffsets[1].x = swapExtent.width;
			blit.dstOffsets[1].y = swapExtent.height;
			blit.srcOffsets[1].z = blit.dstOffsets[1].z = 1;
			vkCmdBlitImage(rtCmd, picture.image, VK_IMAGE_LAYOUT_GENERAL, swapImages[index],
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_LINEAR);
			RT_Barrier(swapImages[index], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
			RT_SubmitAndWait(acquired, drawn);
			present.waitSemaphoreCount = 1;
			present.pWaitSemaphores = &drawn;
			present.swapchainCount = 1;
			present.pSwapchains = &swapchain;
			present.pImageIndices = &index;
			result = vkQueuePresentKHR(rtQueue, &present);
		}
		if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
			vkDeviceWaitIdle(rtDevice);
			vkDestroySwapchainKHR(rtDevice, swapchain, NULL);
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
	vkDeviceWaitIdle(rtDevice);
}

int main(int argc, char **argv) {
	const char *path = NULL, *shot = NULL;
	uint32_t width = 1280, height = 720, samples = 32, spp = 1, i;
	float walk = 0;
	scene_t s = { 0 };
	rtMapSun_t map;
	view_t view = { { 0 } };
	SDL_Window *window = NULL;
	VkSurfaceKHR surface = VK_NULL_HANDLE;
	unsigned char *pixels = NULL;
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
		} else if (!strcmp(argv[a], "--spp") && a + 1 < argc) {
			spp = atoi(argv[++a]);
		} else if (!strcmp(argv[a], "--walk") && a + 1 < argc) {
			walk = (float)atof(argv[++a]);
		} else if (!strcmp(argv[a], "--no-denoise")) {
			view.flags |= FLAG_NO_DENOISE;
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
		RT_Fail("usage: rtspike <scene.rts> (make one with export_scene.py)");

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
			RT_Fail("Vulkan is not installed");
		vkGetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)SDL_LoadFunction(loader, "vkGetInstanceProcAddr");
		RT_CreateInstance(NULL, 0, SDL_getenv("RTSPIKE_VALIDATE") != NULL);
	} else {
		if (SDL_Init(SDL_INIT_VIDEO))
			RT_Fail(SDL_GetError());
		window = SDL_CreateWindow("rtspike", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
			width, height, SDL_WINDOW_VULKAN);
		if (!window)
			RT_Fail(SDL_GetError());
		vkGetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)SDL_Vulkan_GetVkGetInstanceProcAddr();
		{
			const char *extensions[16];
			unsigned count = 16;

			if (!SDL_Vulkan_GetInstanceExtensions(window, &count, extensions))
				RT_Fail(SDL_GetError());
			RT_CreateInstance(extensions, count, SDL_getenv("RTSPIKE_VALIDATE") != NULL);
		}
		if (!SDL_Vulkan_CreateSurface(window, rtInstance, &surface))
			RT_Fail(SDL_GetError());
	}
	RT_CreateDevice(surface);
	DecodeJpegTextures(&s);
	RT_Load(&s.rt, width, height);

	if (shot) {
		rtPush_t push;
		Uint32 start = SDL_GetTicks();
		float exposure = 0.8f;

		pixels = malloc((size_t)width * height * 4);
		for (i = 0; i < samples; i++) {
			FillPush(&map, &view, width, height, &push);
			// --walk: come sideways to the spot, a step a frame
			push.origin[0] -= push.right[0] * walk * (float)(samples - 1 - i);
			push.origin[1] -= push.right[1] * walk * (float)(samples - 1 - i);
			push.flags |= spp << 8;
			push.sunDir[3] = exposure;
			RT_Render(&push, pixels, NULL);
			exposure = RT_Exposure(RT_TakeAverage(), push.up[3]);
		}
		printf("%.1f ms per sample, exposure %.2f\n", (SDL_GetTicks() - start) / (double)samples, exposure);
		SaveShot(shot, pixels, width, height);
	} else {
		Run(window, surface, &map, view, RT_Picture(), width, height);
	}
	return 0;
}
