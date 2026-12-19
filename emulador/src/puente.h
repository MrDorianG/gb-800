// Puente entre el JD-800 y el JD-990 que le sirve de motor de sonido.
//
//   firmware 1.03 (800) --buzón 0:8024, patch D:3DA2--> Puente --MIDI y SysEx--> firmware 1.05 (990) --> audio
//
// El 990 es el de JADE, sin modificar. La conversión de patches es la de JDTools
// (Johannes Schultz, BSD de 3 cláusulas). Por qué así: docs/motor-de-voces.md.
//
// Licencia: GPL v3.
#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <bitset>
#include <memory>
#include <optional>
#include <span>
#include <system_error>
#include <utility>
#include <vector>

#include "multi.h"
#include "placa.h"

namespace jadeLib { class Jade; }

namespace jd800
{
	// Archivos de una carpeta, hasta dos niveles más adentro, con su tamaño
	std::vector<std::pair<std::filesystem::path, uint64_t>> archivos(const std::filesystem::path& _carpeta, std::error_code& _error);

	// ROMs del 990, leídas al arrancar. Nunca se copian ni se incrustan.
	struct Roms990
	{
		std::vector<uint8_t> firmware;	// 512 KiB, versión 1.05
		std::vector<uint8_t> ondas;		// 6 MiB, ya ordenadas como las ve el EP

		// Busca los cuatro archivos por contenido, no por nombre, también en las subcarpetas cercanas.
		// Lanza std::runtime_error si falta alguno.
		static Roms990 leer(const std::filesystem::path& _carpeta);
	};

	class Puente
	{
	public:
		static constexpr unsigned Frecuencia = 44100;
		static constexpr size_t TamPatch990 = 486;

		// Arranca el 990: tarda alrededor de un segundo
		Puente(Placa& _placa, const Roms990& _roms);
		~Puente();

		// Hace correr los dos sintes a la par. Agrega el audio a _audio: izquierda, derecha, de -1 a 1.
		void correr(uint64_t _ms, std::vector<float>& _audio);

		// El 990 ya tiene lo mismo que se está editando en el 800
		bool sincronizado() const;

		// Veces que hubo que recargar los efectos del 990 (ver atenderEfectos)
		unsigned recargas() const { return m_recargas; }

		jadeLib::Jade& jade() { return *m_jade; }	// para las pruebas

	private:
		void atenderModo();
		void atenderPatch();
		void soltarRetenidos();
		void atenderSistema();
		void atenderEfectos();
		bool efectosSanos() const;
		void modo990(uint8_t _modo);
		void sysex(std::span<const uint8_t> _mensaje);
		void atenderVoces();
		void atenderControles();
		void corto(uint8_t _estado, uint8_t _dato1, uint8_t _dato2);
		bool puedeTocar(unsigned _canal) const;
		bool patchRecibido() const;

		Placa& m_placa;
		std::unique_ptr<jadeLib::Jade> m_jade;

		// En Single el 990 está en modo Patch y usa el canal 1. En Multi, en modo Performance: las partes
		// 1 a 5 en los canales 1 a 5 y la Special en el 6. A qué canal responde cada parte lo resuelve el 800.
		Multi m_multi;
		bool m_enMulti = false;
		bool m_cambiando = false;		// el 990 está pasando de un modo al otro
		unsigned m_msCambio = 0;

		std::vector<uint8_t> m_patch800, m_patch800Anterior;	// último convertido y último leído
		std::vector<uint8_t> m_patch990;						// lo último que se le mandó al 990
		struct Corto { uint8_t estado, dato1, dato2; };
		std::deque<Corto> m_retenidos;	// esperan a que llegue un patch entero
		unsigned m_esperaPatch = 0;		// ms que quedan de espera, 0 = no se espera nada

		std::vector<uint32_t> m_programaEfectos;				// instrucciones fijas, como quedaron al arrancar
		enum class Recarga { No, Pendiente, Saliendo, Volviendo } m_recarga = Recarga::No;
		unsigned m_msRecarga = 0;
		unsigned m_recargas = 0;
		std::bitset<128> m_teclas;

		std::array<Placa::Controles, Placa::Partes> m_controles{};
		std::optional<Placa::Sistema> m_sistema;	// lo que tiene el 990, si ya se sabe
		unsigned m_resto = 0;			// muestras que no entraron justo en el ms
	};
}
