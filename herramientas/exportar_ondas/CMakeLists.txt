cmake_minimum_required(VERSION 3.15)
project(exportar_ondas CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Código de JADE (GPL v3), sin modificar
set(RONALDO "${CMAKE_CURRENT_SOURCE_DIR}/../../gearmulator/source/ronaldo")

add_executable(exportar_ondas main.cpp "${RONALDO}/custom_chips/ep/ep_emulator.cpp")
target_include_directories(exportar_ondas PRIVATE "${RONALDO}")
if(MSVC)
	target_compile_options(exportar_ondas PRIVATE /utf-8)
	set_source_files_properties(main.cpp PROPERTIES COMPILE_OPTIONS /W4)
endif()
