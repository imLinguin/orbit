find_package(VulkanHeaders REQUIRED)

set(OVERLAY_SRCS overlay.cpp overlay.h)
set(VULKAN_SRCS  vulkan_dispatch.cpp vulkan_dispatch.h vulkan.cpp)
set(OPENGL_SRCS  opengl.cpp opengl.h)

add_library(orbit_static STATIC ${OVERLAY_SRCS})

add_library(orbit SHARED ${VULKAN_SRCS})
add_library(orbit_gl SHARED ${OPENGL_SRCS})

target_link_libraries(orbit orbit_static)
target_link_libraries(orbit_gl orbit_static)