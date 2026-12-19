// Modo Multi: mantiene en el 990 una copia de lo que tiene el 800.
//
// Se arma lo que el 990 tendría que tener, se compara con su memoria y se le manda por SysEx
// sólo lo distinto, de a un tramo. Si un tramo no llega, se repite. Direcciones: docs/multi.md.
//
// Licencia: GPL v3.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "placa.h"

namespace jadeLib { class Jade; }

namespace jd800
{
	class Multi
	{
	public:
		using Mandar = std::function<void(std::span<const uint8_t>)>;
		Multi(const Placa& _placa, jadeLib::Jade& _jade, Mandar _mandar);

		void empezar();			// al entrar en Multi: el 990 puede tener cualquier cosa
		void atender();			// una vez por ms, con el 990 ya en modo Performance

		bool lista(unsigned _parte) const;		// de 1 a 6: ya se la puede tocar
		bool teclaLista(uint8_t _nota) const;	// de la Special Part
		bool completo() const;

	private:
		struct Zona
		{
			uint32_t direccion = 0;			// en el SysEx del 990
			std::vector<uint16_t> donde;	// y en su memoria, byte por byte. 0 = no se puede o no hay que tocarlo
			std::vector<uint8_t> origen, anterior, quiero;
			std::vector<bool> rechazado;	// el 990 no lo acepta como se le pide
			bool cargando = true;			// falta bastante: mejor no tocar todavía
			size_t faltan = 1;
		};
		static constexpr unsigned Ajustes = 0, Kit = 6, Zonas = 7;	// 1 a 5: los patches

		std::vector<uint8_t> leer(unsigned _zona) const;
		std::vector<uint8_t> convertir(unsigned _zona, const std::vector<uint8_t>& _origen) const;
		bool falta(const Zona& _z, size_t _i) const;
		void contar(Zona& _z) const;
		bool mandarTramo(Zona& _z);

		const Placa& m_placa;
		jadeLib::Jade& m_jade;
		Mandar m_mandar;
		std::array<Zona, Zonas> m_zonas;
		struct Vuelo { Zona* zona = nullptr; size_t desde = 0, largo = 0; unsigned ms = 0; } m_vuelo;
		unsigned m_veces = 0;			// que no llegó el mismo tramo
		unsigned m_ms = 0;
	};
}
