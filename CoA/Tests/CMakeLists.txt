file(GLOB TEST_SOURCES CONFIGURE_DEPENDS "*.cpp")

add_executable(CoATests ${TEST_SOURCES})

target_include_directories(CoATests
    PRIVATE
        ${CMAKE_SOURCE_DIR}
)

target_link_libraries(CoATests
    PRIVATE
        CoA
        Base
        Storm
        BlizzardCore
        lua
        Os
        ConsoleBase
        BLPFile
        Images
        Tempest
        DB
        # Gx's PUBLIC GxVulkan puts ThirdParty/vulkan-headers/VERSION ahead of MSVC's <version>;
        # link the archives by path so its usage requirements do not propagate to the tests.
        $<TARGET_FILE:Gx>
        $<TARGET_FILE:GxVulkan>
        # Client symbols come from ClientDoubles.cpp: they live in Wow's root-level sources, and linking the client
        # libraries for them would pull the whole game into the test binary.
        nvapi
        d3d9.lib
        opengl32.lib
)

add_test(NAME CoATests COMMAND CoATests)

# HwidTrailer is built here from its source: CoATests does not link WowServices, and the trailer round trip is the
# only check that the bytes match the server's decoder.
target_sources(CoATests PRIVATE ${CMAKE_SOURCE_DIR}/WoW/Source/WowServices/HwidTrailer.cpp)

# CoATests links CoA, not Wow, so the pure display policy module is compiled in directly.
target_sources(CoATests PRIVATE ${CMAKE_SOURCE_DIR}/WoW/Source/ConsoleDevice/DisplayFallbackPolicy.cpp)

# CoATests links CoA, not Wow, so the pure chat auto-join policy module is compiled in directly.
target_sources(CoATests PRIVATE ${CMAKE_SOURCE_DIR}/WoW/Source/Ui/ChatChannelAutoJoin.cpp)

if (WIN32)
    target_link_libraries(CoATests PRIVATE advapi32 iphlpapi)
endif ()

# x64: the Streamline SDK headers (sl_consts.h) for the DLSS frame-blob layout test (DlssFrame.h).
if (TARGET streamline_headers)
    target_link_libraries(CoATests PRIVATE streamline_headers)
endif ()
