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
        Gx
        Tempest
)

add_test(NAME CoATests COMMAND CoATests)

# HwidTrailer is built here from its source: CoATests does not link WowServices, and the trailer round trip is the
# only check that the bytes match the server's decoder.
target_sources(CoATests PRIVATE ${CMAKE_SOURCE_DIR}/WoW/Source/WowServices/HwidTrailer.cpp)

if (WIN32)
    target_link_libraries(CoATests PRIVATE advapi32 iphlpapi)
endif ()

# x64: the Streamline SDK headers (sl_consts.h) for the DLSS frame-blob layout test (DlssFrame.h).
if (TARGET streamline_headers)
    target_link_libraries(CoATests PRIVATE streamline_headers)
endif ()
