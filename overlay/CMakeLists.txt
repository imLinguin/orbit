find_package(VulkanHeaders REQUIRED)
include(GNUInstallDirs)

set(OVERLAY_SRCS
        overlay.cpp
        overlay.h
        ipc.cpp
        ipc.h)

set(VULKAN_SRCS
        vulkan_dispatch.cpp
        vulkan_dispatch.h
        vulkan.cpp)

set(OPENGL_SRCS
        opengl.cpp
        opengl.h)

add_library(orbit_static STATIC ${OVERLAY_SRCS})

add_library(orbit SHARED ${VULKAN_SRCS})
add_library(orbit_gl SHARED ${OPENGL_SRCS})

target_link_libraries(orbit orbit_static)
target_link_libraries(orbit_gl orbit_static)

install(TARGETS orbit orbit_gl)

set(ORBIT_LIB_PATH "${CMAKE_INSTALL_FULL_LIBDIR}/liborbit.so")

configure_file(
        VK_LAYER_HEROIC_orbit.json.in
        ${CMAKE_CURRENT_BINARY_DIR}/VK_LAYER_HEROIC_orbit.json
        @ONLY
)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/VK_LAYER_HEROIC_orbit.json
        DESTINATION "${CMAKE_INSTALL_DATADIR}/vulkan/implicit_layer.d"
)