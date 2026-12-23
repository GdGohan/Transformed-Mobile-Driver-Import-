// Lists what the device's Vulkan driver offers of what DXVK asks for.
#include <vulkan/vulkan.h>
#include <cstdio>
#include <cstring>
#include <vector>
int main()
{
	uint32_t api = 0; vkEnumerateInstanceVersion(&api);
	VkApplicationInfo app = { VK_STRUCTURE_TYPE_APPLICATION_INFO }; app.apiVersion = VK_API_VERSION_1_3;
	VkInstanceCreateInfo info = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO }; info.pApplicationInfo = &app;
	VkInstance instance; const VkResult r = vkCreateInstance(&info, 0, &instance);
	printf("loader %u.%u, instance %d\n", VK_VERSION_MAJOR(api), VK_VERSION_MINOR(api), r); if (r) return 1;
	uint32_t n = 0; vkEnumeratePhysicalDevices(instance, &n, 0); std::vector<VkPhysicalDevice> d(n); vkEnumeratePhysicalDevices(instance, &n, d.data());
	for (VkPhysicalDevice p : d)
	{
		VkPhysicalDeviceProperties q; vkGetPhysicalDeviceProperties(p, &q); VkPhysicalDeviceFeatures f; vkGetPhysicalDeviceFeatures(p, &f);
		printf("%s api %u.%u.%u\n", q.deviceName, VK_VERSION_MAJOR(q.apiVersion), VK_VERSION_MINOR(q.apiVersion), VK_VERSION_PATCH(q.apiVersion));
#define F(x) printf("  %-28s %d\n", #x, f.x)
		F(geometryShader); F(shaderClipDistance); F(shaderCullDistance); F(textureCompressionBC); F(textureCompressionASTC_LDR); F(depthClamp); F(depthBiasClamp); F(fillModeNonSolid); F(independentBlend); F(dualSrcBlend); F(multiViewport); F(sampleRateShading); F(samplerAnisotropy); F(robustBufferAccess); F(vertexPipelineStoresAndAtomics); F(fragmentStoresAndAtomics); F(occlusionQueryPrecise); F(imageCubeArray);
		uint32_t e = 0; vkEnumerateDeviceExtensionProperties(p, 0, &e, 0); std::vector<VkExtensionProperties> x(e); vkEnumerateDeviceExtensionProperties(p, 0, &e, x.data());
		for (const char* w : { "VK_EXT_robustness2", "VK_KHR_robustness2", "VK_EXT_depth_clip_enable", "VK_KHR_maintenance5", "VK_KHR_maintenance6", "VK_KHR_load_store_op_none", "VK_EXT_load_store_op_none", "VK_KHR_swapchain", "VK_EXT_custom_border_color", "VK_KHR_pipeline_library", "VK_EXT_graphics_pipeline_library", "VK_EXT_extended_dynamic_state3", "VK_EXT_transform_feedback", "VK_EXT_vertex_attribute_divisor", "VK_EXT_non_seamless_cube_map", "VK_EXT_attachment_feedback_loop_layout" })
		{
			bool has = false; for (auto& y : x) has |= !strcmp(y.extensionName, w); printf("  %-40s %s\n", w, has ? "yes" : "-");
		}
		printf("  %u device extensions\n", e);
	}
}
