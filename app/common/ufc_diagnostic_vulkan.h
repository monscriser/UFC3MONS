#pragma once

#include <vulkan/vulkan.h>
#include <sstream>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace ufc::diagnostic {
inline std::string DescribeVulkan() {
  constexpr auto unavailable = "gpu=unavailable\nvram_mib=unavailable\ndriver=unavailable\nvulkan_capabilities=unavailable\n";
  // The configurator can run without an SDL Vulkan video backend. Probe the system loader directly.
  struct Loader {
#ifdef _WIN32
    HMODULE library = LoadLibraryExW(L"vulkan-1.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    ~Loader() { if (library) FreeLibrary(library); }
    auto Address() const { return library ? GetProcAddress(library, "vkGetInstanceProcAddr") : nullptr; }
#else
    void* library = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    ~Loader() { if (library) dlclose(library); }
    auto Address() const { return library ? dlsym(library, "vkGetInstanceProcAddr") : nullptr; }
#endif
  } loader;
  const auto get = reinterpret_cast<PFN_vkGetInstanceProcAddr>(loader.Address());
  const auto create = get ? reinterpret_cast<PFN_vkCreateInstance>(get(nullptr, "vkCreateInstance")) : nullptr;
  if (!create) return unavailable;
  VkApplicationInfo app{};
  app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
  app.pApplicationName = "UFC3MONS diagnostics";
  app.apiVersion = VK_API_VERSION_1_0;
  VkInstanceCreateInfo info{};
  info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
  info.pApplicationInfo = &app;
  VkInstance instance = VK_NULL_HANDLE;
  if (create(&info, nullptr, &instance) != VK_SUCCESS) return unavailable;
  struct Instance {
    VkInstance handle;
    PFN_vkDestroyInstance destroy;
    ~Instance() { if (destroy) destroy(handle, nullptr); }
  } probe{instance, reinterpret_cast<PFN_vkDestroyInstance>(get(instance, "vkDestroyInstance"))};
  const auto enumerate = reinterpret_cast<PFN_vkEnumeratePhysicalDevices>(get(instance, "vkEnumeratePhysicalDevices"));
  const auto properties = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(get(instance, "vkGetPhysicalDeviceProperties"));
  const auto features = reinterpret_cast<PFN_vkGetPhysicalDeviceFeatures>(get(instance, "vkGetPhysicalDeviceFeatures"));
  const auto memory = reinterpret_cast<PFN_vkGetPhysicalDeviceMemoryProperties>(get(instance, "vkGetPhysicalDeviceMemoryProperties"));
  VkPhysicalDevice devices[8]{};
  uint32_t count = 8;
  if (!enumerate || !properties || !features || !memory) return unavailable;
  const auto result = enumerate(instance, &count, devices);
  if (!count || (result != VK_SUCCESS && result != VK_INCOMPLETE)) return unavailable;
  std::ostringstream text;
  text << "vulkan_listed_devices=" << count << '\n';
  for (uint32_t i = 0; i < count; ++i) {
    VkPhysicalDeviceProperties prop{};
    VkPhysicalDeviceFeatures flags{};
    VkPhysicalDeviceMemoryProperties heaps{};
    properties(devices[i], &prop);
    features(devices[i], &flags);
    memory(devices[i], &heaps);
    std::string name(prop.deviceName);
    if (name.empty() || name.find_first_of("\r\n/\\") != std::string::npos) name = "unavailable";
    uint64_t local_bytes = 0;
    for (uint32_t h = 0; h < heaps.memoryHeapCount; ++h)
      if (heaps.memoryHeaps[h].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) local_bytes += heaps.memoryHeaps[h].size;
    const auto prefix = "gpu_" + std::to_string(i) + "_";
    text << prefix << "model=" << name << '\n';
    text << prefix << "vendor_id=" << prop.vendorID << '\n';
    text << prefix << "device_id=" << prop.deviceID << '\n';
    text << prefix << "driver_version_raw=" << prop.driverVersion << '\n';
    text << prefix << "device_local_mib=" << local_bytes / (1024 * 1024) << '\n';
    text << prefix << "vulkan_api=" << VK_VERSION_MAJOR(prop.apiVersion) << '.' << VK_VERSION_MINOR(prop.apiVersion)
         << '.' << VK_VERSION_PATCH(prop.apiVersion) << '\n';
    text << prefix << "anisotropy=" << flags.samplerAnisotropy << '\n';
    text << prefix << "texture_compression_bc=" << flags.textureCompressionBC << '\n';
    text << prefix << "shader_int64=" << flags.shaderInt64 << '\n';
  }
  return text.str();
}
}  // namespace ufc::diagnostic
