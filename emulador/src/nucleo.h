// Reemplazo del sistema operativo que vive en la ROM interna del H8/532.
//
// No contiene código de Roland. Las llamadas salen de mirar cómo las usa el
// firmware 1.03, y el reparto de tareas sigue la lógica del núcleo del JD-990.
// Qué está verificado y qué es supuesto: docs/rom-interna.md.
//
// Licencia: GPL v3.
#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <vector>

#include "cpu/h8500/machine.hpp"

namespace jd800
{
	class Nucleo
	{
	public:
		static constexpr unsigned Tareas = 16;
		static constexpr unsigned Inactiva = 15;			// corre cuando nadie tiene nada que hacer
		static constexpr uint8_t EventoTiempo = 7;			// así vuelve un vencimiento
		static constexpr uint64_t EstadosPorMs = 10000;		// cristal de 20 MHz, CPU a 10 MHz
		static constexpr uint64_t EstadosPorByteMidi = 3200;	// 10 bits a 31250 baudios

		explicit Nucleo(h8500::Machine& _m);

		// Instala los vectores y el código mínimo en la página 0. Llamar una vez, antes de crear tareas.
		void instalar();
		void crearTarea(unsigned _num, uint8_t _pagina, uint16_t _entrada, uint16_t _pilaInicio, uint16_t _pilaFin);
		// Tarea resuelta en C++: se ejecuta en el acto al recibir un evento.
		void crearTareaNativa(unsigned _num, std::function<void(uint8_t)> _f);
		void arrancar();

		// Evento generado por un chip, dentro de _estados ciclos.
		void avisar(unsigned _tarea, uint8_t _evento, uint64_t _estados);

		// Pone un byte en el cable. Llega a la tarea a velocidad MIDI, detrás de los anteriores.
		void midiEntrada(uint8_t _byte, unsigned _tareaMidi);
		// Estados que faltan para que el cable quede libre
		uint64_t cableOcupado() const { const auto a = m_m.now(); return m_cableLibre > a ? m_cableLibre - a : 0; }
		std::function<void(uint8_t)> midiSalida;

		unsigned actual() const { return m_actual; }
		bool error() const { return !m_error.empty(); }
		const std::string& textoError() const { return m_error; }
		uint32_t llamadas(unsigned _n) const { return m_llamadas[_n & 15]; }
		uint32_t llamadasDesconocidas() const { return m_desconocidas; }

		struct Estado
		{
			bool existe, lista, suspendida;
			uint8_t espera, pendientes;
			uint16_t pilaLibre;		// bytes que nunca se usaron
			uint32_t pc;			// donde quedó (aproximado para la tarea en curso)
		};
		Estado estado(unsigned _num) const;

	private:
		struct Tarea
		{
			bool existe = false, lista = false, suspendida = false, recibeMidi = false;
			uint8_t espera = 0, pendientes = 0;
			uint32_t periodo = 0, resta = 0;
			uint16_t r[8]{};
			uint8_t dp = 0, ep = 0, tp = 0, br = 0;
			uint16_t pilaInicio = 0, pilaFin = 0;
			std::function<void(uint8_t)> nativa;
		};
		static constexpr uint8_t AvisoMidi = 0xFF;	// llegó un byte, no es un evento del firmware
		struct ByteMidi { uint64_t llega; uint8_t valor; };
		struct Aviso { uint64_t cuando; uint8_t tarea, evento; };

		bool trampa(uint8_t _vector);
		void esperar(uint8_t _mascara, bool _midi);
		void mandar(unsigned _tarea, uint8_t _evento);
		bool hayMidi() const { return !m_midi.empty() && m_midi.front().llega <= m_m.now(); }
		bool entregar(Tarea& _t, uint16_t* _r);
		unsigned elegir() const;
		void cambiar(unsigned _nueva);
		void guardar();
		void cargar();
		void fallar(const std::string& _txt);

		bool sePuedeInterrumpir();
		void cambiarDesdeAfuera();
		void pulso(uint64_t _ahora);
		void atenderAvisos(uint64_t _ahora);

		h8500::Machine& m_m;
		std::array<Tarea, Tareas> m_t;
		std::vector<Aviso> m_avisos;
		std::deque<ByteMidi> m_midi;
		uint64_t m_cableLibre = 0;
		std::array<uint32_t, 16> m_llamadas{};
		uint32_t m_desconocidas = 0;
		unsigned m_actual = Inactiva;
		uint8_t m_numero = 0;
		std::string m_error;
	};
}
