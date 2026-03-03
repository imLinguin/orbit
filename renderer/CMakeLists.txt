find_package(CEF REQUIRED)

add_subdirectory(${CEF_LIBCEF_DLL_WRAPPER_PATH} libcef_dll)
ADD_LOGICAL_TARGET("libcef_lib" "${CEF_LIB_DEBUG}" "${CEF_LIB_RELEASE}")

set(RENDERER_TARGET orbitwebrenderer)

set(RENDERER_SRCS
        main.cpp
        orbit_app.cpp
        orbit_app.h
        orbit_handler.cpp
        orbit_handler.h)

SET_CEF_TARGET_OUT_DIR()

add_executable(${RENDERER_TARGET} ${COMMON_SRCS} ${RENDERER_SRCS})
SET_EXECUTABLE_TARGET_PROPERTIES(${RENDERER_TARGET})
add_dependencies(${RENDERER_TARGET} libcef_dll_wrapper)
target_link_libraries(${RENDERER_TARGET} libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS})

COPY_FILES("${RENDERER_TARGET}" "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CEF_TARGET_OUT_DIR}")
COPY_FILES("${RENDERER_TARGET}" "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CEF_TARGET_OUT_DIR}")

if(OS_LINUX AND CMAKE_BUILD_TYPE MATCHES "Release")
    add_custom_command(
        TARGET ${RENDERER_TARGET}
        POST_BUILD
        COMMAND "${CMAKE_STRIP}" "${CEF_TARGET_OUT_DIR}/libcef.so" 
        COMMENT "Stripping debug symbols from libcef.so"
    )
endif()

# Set SUID permissions on the chrome-sandbox target.
SET_LINUX_SUID_PERMISSIONS("${RENDERER_TARGET}" "${CEF_TARGET_OUT_DIR}/chrome-sandbox")