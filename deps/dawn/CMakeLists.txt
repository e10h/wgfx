add_library(webgpu_dawn STATIC IMPORTED GLOBAL)
add_library(dawn::webgpu_dawn ALIAS webgpu_dawn)

if(APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64")
	set(DAWN_LIB_PATH "${CMAKE_CURRENT_SOURCE_DIR}/lib/macos-arm64/libwebgpu_dawn.a")
elseif(APPLE)
	set(DAWN_LIB_PATH "${CMAKE_CURRENT_SOURCE_DIR}/lib/macos-x64/libwebgpu_dawn.a")
elseif(WIN32)
	set(DAWN_LIB_PATH "${CMAKE_CURRENT_SOURCE_DIR}/lib/windows-x64/webgpu_dawn.lib")
else()
	set(DAWN_LIB_PATH "${CMAKE_CURRENT_SOURCE_DIR}/lib/linux-x64/libwebgpu_dawn.a")
endif()

set_target_properties(webgpu_dawn PROPERTIES
	IMPORTED_LOCATION "${DAWN_LIB_PATH}"
	INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

if(APPLE)
	set_property(TARGET webgpu_dawn APPEND PROPERTY INTERFACE_LINK_LIBRARIES
		"-framework CoreFoundation"
		"-framework Foundation"
		"-framework IOSurface"
		"-framework Metal"
		"-framework QuartzCore"
	)
endif()
