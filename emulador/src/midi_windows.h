// Puertos MIDI de Windows (WinMM).
// Licencia: GPL v3.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace jd800
{
	class MidiWindows
	{
	public:
		static std::vector<std::string> entradas();
		static std::vector<std::string> salidas();

		// Lanza std::runtime_error si el puerto no existe o está ocupado
		MidiWindows(const std::string& _entrada, const std::string& _salida);
		~MidiWindows();

		// Bytes que llegaron desde la última vez
		std::vector<uint8_t> recibir();
		// Byte suelto, como sale del sinte. Se manda al completarse el mensaje.
		void enviar(uint8_t _byte);

	private:
		struct Interno;
		std::unique_ptr<Interno> m;
	};

	// Junta los bytes que salen del sinte en mensajes enteros, que es lo que pide Windows.
	// Entiende "running status": el sinte no repite el primer byte si es igual al anterior.
	class ArmadorMidi
	{
	public:
		// Devuelve el mensaje si este byte lo completó, o vacío
		std::vector<uint8_t> agregar(uint8_t _byte);

	private:
		std::vector<uint8_t> m_mensaje;
		uint8_t m_estado = 0;
	};
}
