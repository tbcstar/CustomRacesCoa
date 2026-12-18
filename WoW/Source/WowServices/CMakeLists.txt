file(GLOB_RECURSE PRIVATE_SOURCES CONFIGURE_DEPENDS "*.cpp")

add_library(WowServices STATIC
    ${PRIVATE_SOURCES}
)

target_include_directories(WowServices
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

# HwidTrailer: SMBIOS through kernel32, adapters through iphlpapi, MachineGuid through advapi32 (TPM goes through tbs.dll).
if (WIN32)
    target_link_libraries(WowServices
        PUBLIC
            advapi32
            iphlpapi
    )
endif ()
