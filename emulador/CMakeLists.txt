cmake_minimum_required(VERSION 3.15)
project(jd800emu CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)	# la misma que usa JADE

# Código de JADE (GPL v3), sin modificar
set(JADE "${CMAKE_CURRENT_SOURCE_DIR}/../gearmulator/source")
file(GLOB H8500 "${JADE}/cpu/h8500/*.cpp")

add_library(jade_cpu STATIC ${H8500} "${JADE}/framework/hardwareLib/hd44780.cpp")
target_include_directories(jade_cpu PUBLIC "${JADE}" "${JADE}/cpu" "${JADE}/framework")

add_library(jd800 STATIC src/nucleo.cpp src/placa.cpp)
target_include_directories(jd800 PUBLIC src)
target_link_libraries(jd800 PUBLIC jade_cpu)

# El JD-990 de JADE. Se enlaza lo que ya compiló la fase 1: ver docs/hardware.md
set(JADE_BUILD "${CMAKE_CURRENT_SOURCE_DIR}/../gearmulator/temp/cmake_vs22/source" CACHE PATH "Compilación de JADE")
set(JADE_LIBS
	"${JADE_BUILD}/ronaldo/jade/jadeLib/Release/jadeLib.lib"
	"${JADE_BUILD}/framework/hardwareLib/Release/hardwareLib.lib"
	"${JADE_BUILD}/cpu/h8500/Release/h8500.lib"
	"${JADE_BUILD}/cpu/mc68k/Release/68kEmu.lib"
	"${JADE_BUILD}/ronaldo/custom_chips/ep/Release/epLib.lib"
	"${JADE_BUILD}/ronaldo/custom_chips/tvf/Release/tvfLib.lib"
	"${JADE_BUILD}/ronaldo/common/Release/rLib.lib"
	"${JADE_BUILD}/framework/synthLib/Release/synthLib.lib"
	"${JADE_BUILD}/framework/baseLib/Release/baseLib.lib"
	"${JADE_BUILD}/3rdparty/libresample/Release/resample.lib"
	"${JADE_BUILD}/3rdparty/jdtools/Release/jdtools.lib"
	"${JADE_BUILD}/3rdparty/miniz/Release/miniz.lib"
	"${JADE_BUILD}/cpu/dsp56300/source/asmjit/Release/asmjit.lib"
	"${JADE_BUILD}/cpu/dsp56300/source/dsp56kBase/Release/dsp56kBase.lib"
	"${JADE_BUILD}/cpu/dsp56300/source/vtuneSdk/Release/vtuneSdk.lib")
foreach(l ${JADE_LIBS})
	if(NOT EXISTS "${l}")
		message(FATAL_ERROR "Falta ${l}. Compilá JADE en Release primero (docs/hardware.md).")
	endif()
endforeach()

add_library(puente STATIC src/puente.cpp src/multi.cpp src/motor.cpp)
target_link_libraries(puente PUBLIC jd800 ${JADE_LIBS})
target_compile_definitions(puente PUBLIC ASMJIT_STATIC NOMINMAX _CRT_SECURE_NO_WARNINGS)
# SYSTEM: son cabeceras ajenas, sus advertencias no nos interesan
target_include_directories(puente SYSTEM PUBLIC "${JADE}/ronaldo" "${JADE}/ronaldo/jade" "${JADE}/ronaldo/custom_chips/ep"
	"${JADE}/3rdparty" "${JADE}/3rdparty/jdtools" "${JADE}/cpu/dsp56300/source" "${JADE}/cpu/dsp56300/source/asmjit/src")

add_executable(jd800_consola src/consola.cpp)
target_link_libraries(jd800_consola PRIVATE jd800)

add_library(midi_windows STATIC src/midi_windows.cpp)
target_include_directories(midi_windows PUBLIC src)
target_link_libraries(midi_windows PUBLIC winmm)

add_library(audio_windows STATIC src/audio_windows.cpp)
target_include_directories(audio_windows PUBLIC src)
target_link_libraries(audio_windows PUBLIC ole32 avrt)

add_executable(jd800_vivo src/vivo.cpp)
target_link_libraries(jd800_vivo PRIVATE puente midi_windows audio_windows)

enable_testing()
add_executable(prueba_nucleo tests/prueba_nucleo.cpp)
target_link_libraries(prueba_nucleo PRIVATE jd800)
add_test(NAME nucleo COMMAND prueba_nucleo)

# Necesita el firmware: se lee al correr la prueba, nunca se copia
set(FIRMWARE "${CMAKE_CURRENT_SOURCE_DIR}/../roms/JD-800 (1.03).bin")
add_executable(prueba_control tests/prueba_control.cpp)
target_link_libraries(prueba_control PRIVATE jd800 midi_windows)
if(EXISTS "${FIRMWARE}")
	add_test(NAME control COMMAND prueba_control "${FIRMWARE}")
endif()

set(ROMS990 "${CMAKE_CURRENT_SOURCE_DIR}/../roms/roms del 990")
add_executable(prueba_sonido tests/prueba_sonido.cpp)
target_link_libraries(prueba_sonido PRIVATE puente)
add_executable(prueba_sinte tests/prueba_sinte.cpp)
target_link_libraries(prueba_sinte PRIVATE puente)
add_executable(prueba_manual tests/prueba_manual.cpp)
target_link_libraries(prueba_manual PRIVATE puente)
add_executable(prueba_multi tests/prueba_multi.cpp)
target_link_libraries(prueba_multi PRIVATE puente)
add_executable(prueba_estado tests/prueba_estado.cpp)
target_link_libraries(prueba_estado PRIVATE puente)
add_executable(prueba_panel tests/prueba_panel.cpp)
target_link_libraries(prueba_panel PRIVATE puente)
add_executable(prueba_larga tests/prueba_larga.cpp)
target_link_libraries(prueba_larga PRIVATE puente)
add_executable(prueba_patches tests/prueba_patches.cpp)
target_link_libraries(prueba_patches PRIVATE puente)
if(EXISTS "${FIRMWARE}" AND EXISTS "${ROMS990}")
	add_test(NAME sonido COMMAND prueba_sonido "${FIRMWARE}" "${ROMS990}")
	add_test(NAME sinte COMMAND prueba_sinte "${FIRMWARE}" "${ROMS990}")
	add_test(NAME manual COMMAND prueba_manual "${FIRMWARE}" "${ROMS990}")
	add_test(NAME multi COMMAND prueba_multi "${FIRMWARE}" "${ROMS990}")
	add_test(NAME estado COMMAND prueba_estado "${CMAKE_CURRENT_SOURCE_DIR}/../roms")
	add_test(NAME panel COMMAND prueba_panel "${CMAKE_CURRENT_SOURCE_DIR}/../roms")
	add_test(NAME larga COMMAND prueba_larga "${FIRMWARE}" "${ROMS990}" 3)
	add_test(NAME patches COMMAND prueba_patches "${FIRMWARE}" "${ROMS990}")
endif()

# Comparación con grabaciones: docs/comparacion.md
add_executable(grabar_ondas ../herramientas/comparar/grabar_ondas.cpp)
target_link_libraries(grabar_ondas PRIVATE puente)

# Necesita loopMIDI y jd800_vivo andando: se corre a mano
add_executable(prueba_puertos tests/prueba_puertos.cpp)
target_link_libraries(prueba_puertos PRIVATE midi_windows)

if(MSVC)
	foreach(t jade_cpu jd800 jd800_consola jd800_vivo midi_windows prueba_nucleo prueba_control prueba_puertos puente prueba_sonido prueba_patches prueba_sinte prueba_larga prueba_estado prueba_panel prueba_manual prueba_multi grabar_ondas audio_windows)
		target_compile_options(${t} PRIVATE /utf-8)
	endforeach()
	foreach(t jd800 jd800_consola jd800_vivo midi_windows prueba_nucleo prueba_control prueba_puertos puente prueba_sonido prueba_patches prueba_sinte prueba_larga prueba_estado prueba_panel prueba_manual prueba_multi grabar_ondas audio_windows)
		target_compile_options(${t} PRIVATE /W4 /wd4100)
	endforeach()
endif()
