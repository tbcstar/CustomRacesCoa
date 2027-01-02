// The engine compiles with VK_NO_PROTOTYPES and resolves every entry point itself; the FSR 3.1
// backend calls the Vulkan API directly, so its sources get the prototypes and link vulkan-1.lib.
#pragma once
#undef VK_NO_PROTOTYPES