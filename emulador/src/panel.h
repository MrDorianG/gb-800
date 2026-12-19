// El panel del JD-800: qué número tiene cada control y qué byte del patch cambia.
// Los nombres los dice el modo de prueba del firmware (EXIT + BANK 5 y BANK 7); ver docs/panel.md.
// Licencia: GPL v3.
#pragma once

#include <array>
#include <cstdint>

namespace jd800::panel
{
	// Un tone mide 72 bytes y en el patch en edición (Placa::edicion) el A empieza en 94
	constexpr unsigned InicioTones = 94, TamTone = 72;
	constexpr unsigned Capas = 33, Activos = 34;	// un bit por tone: cuáles suenan y cuáles mueven los sliders

	struct Deslizador
	{
		uint8_t numero;			// el que manda el panel
		uint8_t byte;			// dentro del tone
		int8_t cero;			// lo que se resta para mostrarlo como el LCD, o -1 si no es directo
		const char* nombre;
	};

	// Mueven los tones activos
	constexpr std::array<Deslizador, 55> Deslizadores{{
		{0x16, 2, 0, "LFO1 Rate"}, {0x0F, 3, 0, "LFO1 Delay"}, {0x14, 4, 50, "LFO1 Fade"},
		{0x15, 8, 0, "LFO2 Rate"}, {0x22, 9, 0, "LFO2 Delay"}, {0x21, 10, 50, "LFO2 Fade"},
		{0x25, 17, 48, "WG Pitch coarse"}, {0x24, 18, 50, "WG Pitch fine"}, {0x1F, 19, 0, "WG Pitch random"}, {0x26, 20, -1, "WG Key follow"},
		{0x20, 23, 50, "WG LFO1"}, {0x2C, 24, 50, "WG LFO2"}, {0x2E, 25, 50, "WG Lever"}, {0x23, 26, 50, "WG A-touch mod"},
		{0x03, 27, 50, "Pitch env Velocity"}, {0x05, 28, 50, "Pitch env Time velocity"}, {0x06, 29, -1, "Pitch env Time key follow"},
		{0x04, 30, 50, "Pitch env L0"}, {0x2D, 31, 0, "Pitch env T1"}, {0x2B, 32, 50, "Pitch env L1"},
		{0x29, 33, 0, "Pitch env T2"}, {0x28, 34, 0, "Pitch env T3"}, {0x2A, 35, 50, "Pitch env L2"},
		{0x08, 37, 0, "TVF Cutoff"}, {0x0A, 38, 0, "TVF Resonance"}, {0x0C, 39, -1, "TVF Key follow"},
		{0x0B, 40, 50, "TVF A-touch"}, {0x09, 42, 50, "TVF LFO"}, {0x0E, 43, 50, "TVF Env"},
		{0x1C, 44, 50, "TVF env Velocity"}, {0x19, 45, 50, "TVF env Time velocity"}, {0x1B, 46, -1, "TVF env Time key follow"},
		{0x17, 47, 0, "TVF env T1"}, {0x1D, 48, 0, "TVF env L1"}, {0x1E, 49, 0, "TVF env T2"}, {0x1A, 50, 0, "TVF env L2"},
		{0x18, 51, 0, "TVF env T3"}, {0x30, 52, 0, "TVF env Sustain"}, {0x32, 53, 0, "TVF env T4"}, {0x31, 54, 0, "TVF env L4"},
		{0x0D, 56, -1, "TVA Bias point"}, {0x36, 57, 10, "TVA Bias level"}, {0x07, 58, 0, "TVA Level"},
		{0x34, 59, 50, "TVA A-touch"}, {0x35, 61, 50, "TVA LFO"},
		{0x33, 62, 50, "TVA env Velocity"}, {0x2F, 63, 50, "TVA env Time velocity"}, {0x3A, 64, -1, "TVA env Time key follow"},
		{0x38, 65, 0, "TVA env T1"}, {0x3E, 66, 0, "TVA env L1"}, {0x3C, 67, 0, "TVA env T2"}, {0x39, 68, 0, "TVA env L2"},
		{0x3B, 69, 0, "TVA env T3"}, {0x37, 70, 0, "TVA env Sustain"}, {0x3D, 71, 0, "TVA env T4"},
	}};
	// PALETTE: un slider por tone, sobre el último parámetro que se tocó
	constexpr std::array<uint8_t, 4> Palette{0x10, 0x13, 0x12, 0x11};
	constexpr uint8_t DeslizadorValor = 0x27;	// VALUE: mueve lo que marca el cursor

	// Por número de control: en qué valor queda el parámetro para cada posición del slider (0 a 127)
	using Curvas = std::array<std::array<uint8_t, 128>, 64>;

	// Luces, por número. El firmware manda 80 apagada, 81 prendida, 82 titilando.
	enum class Luz : uint8_t { Apagada, Prendida, Titila };
	using Luces = std::array<Luz, 64>;
	// Los cuatro botones TONE A a D con sus luces, y el que cambia para qué sirven
	constexpr std::array<uint8_t, 4> BotonesTone{0x2B, 0x2A, 0x29, 0x28}, LucesTone{0x0B, 0x0A, 0x09, 0x08};
	constexpr uint8_t BotonLayerActive = 0x12;
	// Display de dos dígitos: a, b, c, d, e, f, g, punto
	constexpr uint8_t Segmentos[2][8] = {
		{0x21, 0x20, 0x25, 0x26, 0x27, 0x23, 0x22, 0x24},
		{0x29, 0x2A, 0x2F, 0x2D, 0x2C, 0x28, 0x2E, 0x2B}};
}
