// Which render targets does the phone's video chip keep compressed (AFBC/AFRC)?
#include <stdio.h>
#include <string.h>
#include <vector>
#include <vulkan/vulkan.h>
int main()
{
	VkApplicationInfo app = { VK_STRUCTURE_TYPE_APPLICATION_INFO }; app.apiVersion = VK_API_VERSION_1_3; VkInstanceCreateInfo ici = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO }; ici.pApplicationInfo = &app; VkInstance in; if (vkCreateInstance(&ici, 0, &in)) return 1;
	u_int32_t n = 1; VkPhysicalDevice pd; vkEnumeratePhysicalDevices(in, &n, &pd);
	float pr = 1; VkDeviceQueueCreateInfo q = { VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO }; q.queueCount = 1; q.pQueuePriorities = &pr; const char* ext[] = { "VK_EXT_image_compression_control" };
	VkPhysicalDeviceImageCompressionControlFeaturesEXT f = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_COMPRESSION_CONTROL_FEATURES_EXT }; f.imageCompressionControl = 1;
	VkDeviceCreateInfo dci = { VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &f }; dci.queueCreateInfoCount = 1; dci.pQueueCreateInfos = &q; dci.enabledExtensionCount = 1; dci.ppEnabledExtensionNames = ext; VkDevice d; if (VkResult r = vkCreateDevice(pd, &dci, 0, &d)) { printf("device %d\n", r); return 1; }
	auto get = (PFN_vkGetImageSubresourceLayout2EXT)vkGetDeviceProcAddr(d, "vkGetImageSubresourceLayout2EXT"); if (!get) { printf("no layout2\n"); return 1; }
	struct { const char* name; VkFormat f, srgb; } formats[] = { { "B8G8R8A8", VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_B8G8R8A8_SRGB }, { "R8G8B8A8", VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_SRGB }, { "B10G11R11", VK_FORMAT_B10G11R11_UFLOAT_PACK32, VK_FORMAT_UNDEFINED }, { "RGBA16F", VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_UNDEFINED }, { "A2B10G10R10", VK_FORMAT_A2B10G10R10_UNORM_PACK32, VK_FORMAT_UNDEFINED }, { "R16F", VK_FORMAT_R16_SFLOAT, VK_FORMAT_UNDEFINED }, { "R32F", VK_FORMAT_R32_SFLOAT, VK_FORMAT_UNDEFINED }, { "D24S8", VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_UNDEFINED }, { "D32S8", VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_UNDEFINED }, { "D16", VK_FORMAT_D16_UNORM, VK_FORMAT_UNDEFINED } };
	for (auto& x : formats) for (int how = 0; how < 5; ++how)
	{
		const bool depth = strchr("D", x.name[0]) != 0; VkFormat list[2] = { x.f, x.srgb }; VkImageFormatListCreateInfo l = { VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO }; l.viewFormatCount = 2; l.pViewFormats = list;
		VkImageCreateInfo i = { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO }; i.imageType = VK_IMAGE_TYPE_2D; i.format = x.f; i.extent = { 2772, 1272, 1 }; i.mipLevels = i.arrayLayers = 1; i.samples = VK_SAMPLE_COUNT_1_BIT;
		i.usage = VK_IMAGE_USAGE_SAMPLED_BIT | (depth ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT); const char* what = "drawn and read";
		if (how >= 1) { i.usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT; what = "+ copied"; }
		if (how == 2) { if (!x.srgb) continue; i.flags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT; i.pNext = &l; what = "+ copied, two formats"; }
		if (how == 3) { if (!x.srgb) continue; i.flags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT; what = "+ copied, any format"; }
		if (how == 4) { if (depth) continue; i.usage |= VK_IMAGE_USAGE_STORAGE_BIT; what = "+ copied, storage"; }
		VkImageCompressionControlEXT c = { VK_STRUCTURE_TYPE_IMAGE_COMPRESSION_CONTROL_EXT }; c.pNext = i.pNext; i.pNext = &c;
		VkImage im; if (VkResult r = vkCreateImage(d, &i, 0, &im)) { printf("%-12s %-24s error %d\n", x.name, what, r); continue; } VkMemoryRequirements m; vkGetImageMemoryRequirements(d, im, &m);
		VkImageCompressionPropertiesEXT p = { VK_STRUCTURE_TYPE_IMAGE_COMPRESSION_PROPERTIES_EXT }; VkSubresourceLayout2EXT out = { VK_STRUCTURE_TYPE_SUBRESOURCE_LAYOUT_2_EXT, &p }; VkImageSubresource2EXT s = { VK_STRUCTURE_TYPE_IMAGE_SUBRESOURCE_2_EXT }; s.imageSubresource.aspectMask = depth ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT; get(d, im, &s, &out);
		printf("%-12s %-24s %s (%x, rates %x) %.1f MB\n", x.name, what, p.imageCompressionFlags == VK_IMAGE_COMPRESSION_DISABLED_EXT ? "NOT COMPRESSED" : "compressed", p.imageCompressionFlags, p.imageCompressionFixedRateFlags, m.size / 1048576.0); vkDestroyImage(d, im, 0);
	}
}
