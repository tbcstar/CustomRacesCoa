# The Vulkan backend: CGxDeviceVulkan (the CGxDevice subclass the engine's factory creates for GxApi_Vulkan)
# over the engine-agnostic Vulkan tier under Vulkan/ (loader, context, memory, frame, textures, pipelines).
#
# A target of its own, apart from Gx, for one reason: the C++ standard. The decompiled engine is built as
# C++17 and stays that way; the Vulkan tier is C++20. Gx and GxVulkan need each other (Gx.cpp calls
# CreateCGxDeviceVulkan, the device calls into CGxDevice), which two static libraries can do: the executable
# links both and the MSVC linker resolves across them in any order.
file(GLOB_RECURSE GX_VULKAN_SOURCES CONFIGURE_DEPENDS "*.cpp")

add_library(GxVulkan STATIC
    ${GX_VULKAN_SOURCES}
)

set_target_properties(GxVulkan PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_include_directories(GxVulkan
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

target_link_libraries(GxVulkan
    PUBLIC
        VulkanHeaders
)

# AMD FidelityFX FSR 3.1 upscaler (FidelityFX SDK 2.4.0, MIT), vendored under ThirdParty/fsr3 from wooee-i: its
# upscaler and Vulkan backend with the committed SPIR-V permutations, no runtime DLL.
set(FSR3_DIR ${CMAKE_SOURCE_DIR}/ThirdParty/fsr3)
set(FSR3_KIT ${FSR3_DIR}/Kits/FidelityFX)
add_library(Fsr3Upscaler STATIC
    ${FSR3_KIT}/upscalers/fsr3/internal/ffx_fsr3upscaler.cpp
    ${FSR3_KIT}/upscalers/fsr3/internal/ffx_fsr3upscaler_shaderblobs.cpp
    ${FSR3_KIT}/backend/vk/ffx_vk.cpp
    ${FSR3_KIT}/backend/vk/ffx_backends_vk.cpp
    ${FSR3_KIT}/api/internal/ffx_assert.cpp
    ${FSR3_KIT}/api/internal/ffx_message.cpp
    ${FSR3_KIT}/api/internal/ffx_object_management.cpp
)
target_include_directories(Fsr3Upscaler PRIVATE
    ${FSR3_DIR}/compat
    ${FSR3_DIR}/permutations/vk
)
target_include_directories(Fsr3Upscaler SYSTEM PUBLIC
    ${FSR3_KIT}/upscalers/fsr3/include
    ${FSR3_KIT}/backend/vk
    ${FSR3_KIT}/api/include
    ${FSR3_DIR}/compat
)
if (MSVC)
    target_compile_options(Fsr3Upscaler PRIVATE /w "/FI${FSR3_DIR}/compat/ffx_wowee_compat.h")
    # The SDK backend calls vkCreateImage & co. directly: prototypes for it, and the loader's import library.
    set_source_files_properties(
        ${FSR3_KIT}/backend/vk/ffx_vk.cpp
        ${FSR3_KIT}/backend/vk/ffx_backends_vk.cpp
        PROPERTIES COMPILE_OPTIONS "/FI${FSR3_DIR}/compat/ffx_wowee_vkapi.h")
endif ()
set_target_properties(Fsr3Upscaler PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)
target_link_libraries(Fsr3Upscaler PUBLIC VulkanHeaders)
if (MSVC)
    target_link_libraries(Fsr3Upscaler PRIVATE ${FSR3_DIR}/compat/vulkan-1.lib)
endif ()
target_link_libraries(GxVulkan PUBLIC Fsr3Upscaler)

if (WOWDECOMP_RETAIL_ASSETS)
    target_compile_definitions(GxVulkan PRIVATE WOWDECOMP_RETAIL_ASSETS=1)
endif ()

# r55: the DLSS headers (sl.h, sl_dlss.h, sl_helpers_vk.h); sl.interposer.dll is loaded at run time from Vulkan\.
if (TARGET streamline_headers)
    target_link_libraries(GxVulkan PRIVATE streamline_headers)
endif ()
