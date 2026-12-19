# El plugin: VST3 y standalone. El sinte está en ../emulador; acá sólo está lo que lo une a JUCE.
cmake_minimum_required(VERSION 3.22)
project(jd800plugin VERSION 0.9.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)

add_subdirectory(../emulador emulador EXCLUDE_FROM_ALL)
# El JUCE que trae JADE (versión 7, usado bajo GPL v3), sin modificar
add_subdirectory(../gearmulator/source/3rdparty/JUCE juce EXCLUDE_FROM_ALL)

juce_add_plugin(JD800
	COMPANY_NAME "Garyware"
	PRODUCT_NAME "GD-800"
	BUNDLE_ID "ar.garyware.gd800"
	PLUGIN_MANUFACTURER_CODE Ejdx
	PLUGIN_CODE Jd80
	FORMATS VST3 Standalone
	IS_SYNTH TRUE
	NEEDS_MIDI_INPUT TRUE
	NEEDS_MIDI_OUTPUT TRUE
	EDITOR_WANTS_KEYBOARD_FOCUS FALSE
	VST3_CATEGORIES Instrument Synth
	VST3_AUTO_MANIFEST FALSE
	COPY_PLUGIN_AFTER_BUILD FALSE)

# Barlow, de Jeremy Tribby: SIL OFL 1.1 (src/fuentes/OFL.txt)
juce_add_binary_data(JD800_Fuentes HEADER_NAME fuentes.h NAMESPACE fuentes SOURCES
	src/fuentes/Barlow-500.ttf src/fuentes/Barlow-Italic-500.ttf
	src/fuentes/BarlowCondensed-600.ttf src/fuentes/BarlowCondensed-700.ttf)

target_sources(JD800 PRIVATE src/procesador.cpp src/ventana.cpp)
target_compile_definitions(JD800 PUBLIC
	JUCE_WEB_BROWSER=0
	JUCE_USE_CURL=0
	JUCE_VST3_CAN_REPLACE_VST2=0
	JUCE_DISPLAY_SPLASH_SCREEN=0)	# JUCE 7 lo permite porque el proyecto es GPL v3
target_link_libraries(JD800
	PRIVATE puente JD800_Fuentes juce::juce_audio_utils
	PUBLIC juce::juce_recommended_config_flags)
if(MSVC)
	target_compile_options(JD800 PRIVATE /utf-8 /W4 /wd4100)
endif()

# Carga el VST3 ya compilado, como lo haría un DAW
add_executable(prueba_plugin tests/prueba_plugin.cpp)
target_compile_definitions(prueba_plugin PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1
	JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(prueba_plugin PRIVATE juce::juce_audio_processors juce::juce_audio_utils juce::juce_recommended_config_flags)
if(MSVC)
	target_compile_options(prueba_plugin PRIVATE /utf-8)
endif()

# Prueba la ventana y lo interno del procesador, sin pasar por un DAW
add_executable(prueba_ventana tests/prueba_ventana.cpp)
target_compile_definitions(prueba_ventana PRIVATE JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(prueba_ventana PRIVATE JD800 puente juce::juce_audio_utils juce::juce_recommended_config_flags)
if(MSVC)
	target_compile_options(prueba_ventana PRIVATE /utf-8)
endif()
