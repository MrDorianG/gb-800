#include "multi.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <utility>

#include "JD-800.hpp"
#include "JD-990.hpp"
#include "JDTools.hpp"

#include "jadeLib/firmwareHacks.h"
#include "jadeLib/jade.h"
#include "jadeLib/jadeSysex.h"

static_assert(sizeof(SpecialSetup800) == jd800::Placa::TamKit);

namespace jd800
{
	namespace sx = jadeLib::sysex;
	namespace fw = jadeLib::fw;

	// Medido: con tramos de 40 bytes la carga entera tarda 7,7 s, y con 128, 6,0 s
	static constexpr size_t TramoLargo = 128, TramoCorto = 4;
	static constexpr unsigned EsperaTramo = 400, Intentos = 3, CadaCuanto = 10;	// ms, veces, ms
	static constexpr size_t Bastante = 24;	// bytes: con menos, es una edición y no un patch nuevo

	// Performance del 990: 47 bytes comunes y 8 partes. En el SysEx cada parte ocupa 12 bytes y en
	// la memoria 11, y entre los comunes y las partes hay un byte que no se guarda.
	static constexpr uint16_t MemoriaPerformance = 0xCCFE;
	static constexpr size_t Comunes = 47, InicioPartes = 48, TamParte990 = 12;
	static constexpr unsigned ParteRitmo = 7;

	// Las cuatro llaves del grupo A: distorsión, phaser, spectrum y enhancer
	static constexpr size_t GrupoA = offsetof(Patch990, effect) + offsetof(Patch990::Effect, groupAblockSwitch1);
	static_assert(offsetof(Patch990::Effect, groupAblockSwitch4) - offsetof(Patch990::Effect, groupAblockSwitch1) == 3);

	static constexpr size_t ComunKit = 58, TamTecla990 = 106, TeclaSinMemoria = 19;

	Multi::Multi(const Placa& _placa, jadeLib::Jade& _jade, Mandar _mandar) : m_placa(_placa), m_jade(_jade), m_mandar(std::move(_mandar))
	{
		auto& a = m_zonas[Ajustes];
		a.direccion = sx::makeAddress(sx::AreaTempPerf, 0, 0, 0);
		a.donde.resize(sx::PerfSize);
		for(size_t i = 0; i < Comunes; ++i)
			a.donde[i] = uint16_t(MemoriaPerformance + i);
		for(size_t i = InicioPartes; i < a.donde.size(); ++i)
		{
			const auto parte = (i - InicioPartes) / TamParte990, byte = (i - InicioPartes) % TamParte990;
			// El banco y el número de patch (2 y 3) no se tocan: el 990 cargaría uno de los suyos
			if(byte != 2 && byte != 3 && byte != 11)
				a.donde[i] = uint16_t(MemoriaPerformance + Comunes + parte * 11 + byte);
		}

		for(unsigned p = 1; p <= 5; ++p)
		{
			auto& z = m_zonas[p];
			z.direccion = sx::makeAddress(sx::AreaTempPerfPatch, uint8_t(p - 1), 0, 0);
			z.donde.resize(sizeof(Patch990));
			for(size_t i = 0; i < z.donde.size(); ++i)
				z.donde[i] = uint16_t(fw::tempPatchSramOffset(uint32_t(i)) + (p - 1) * fw::TempPatchSize);
			// En Multi no se usan los efectos de cada patch, pero el 990 igual mira dos cosas (docs/multi.md):
			// le aplica el grupo A a la parte 1, y el tipo de reverb de cualquier parte pisa el de todas.
			// Se apaga lo primero, y el resto del bloque ni se toca.
			for(size_t i = offsetof(Patch990, effect); i < offsetof(Patch990, effect) + sizeof(Patch990::Effect); ++i)
				if(i < GrupoA || i >= GrupoA + 4)
					z.donde[i] = 0;
		}

		// El orden interno de una tecla está en JADE, pero no a la vista. Se lo deduce con una memoria
		// falsa donde cada byte dice su propio lugar.
		auto& k = m_zonas[Kit];
		k.direccion = sx::makeAddress(sx::AreaTempRhythm, 0, 0, 0);
		std::vector<uint8_t> falsa(0x10000), orden;
		const uint32_t porTecla = TamTecla990 - 1;
		for(uint32_t i = 0; i < porTecla; ++i)
			falsa[fw::TempRhythmKeysSramBase + i] = uint8_t(i);
		fw::readTempRhythm(falsa, orden);
		k.donde.resize(sizeof(SpecialSetup990));
		for(size_t i = 0; i < ComunKit; ++i)
			k.donde[i] = uint16_t(fw::TempRhythmSramBase + i);
		for(size_t i = ComunKit; i < k.donde.size(); ++i)
		{
			const auto tecla = (i - ComunKit) / TamTecla990, byte = (i - ComunKit) % TamTecla990;
			if(byte != TeclaSinMemoria)
				k.donde[i] = uint16_t(fw::TempRhythmKeysSramBase + tecla * porTecla + orden[ComunKit + byte]);
		}
	}

	void Multi::empezar()
	{
		for(auto& z : m_zonas)
		{
			z.origen.clear();
			z.anterior.clear();
			z.quiero.clear();
			z.cargando = true;
			z.faltan = 1;
		}
		m_vuelo = {};
		m_veces = 0;
	}

	std::vector<uint8_t> Multi::leer(const unsigned _zona) const
	{
		if(_zona == Kit)
			return m_placa.kit();
		if(_zona != Ajustes)
			return m_placa.patchEdicion(_zona);
		std::vector<uint8_t> r;
		for(unsigned p = 1; p <= Placa::Partes; ++p)
		{
			const auto d = m_placa.datosParte(p);
			r.insert(r.end(), {d.nivel, d.pan, d.salida, d.modoEfectos, d.nivelEfectos});
		}
		const auto e = m_placa.efectosMulti();
		r.insert(r.end(), e.begin(), e.end());
		return r;
	}

	// El pan del 800 va de 0 a 60 y el del 990 de 0 a 100. Misma cuenta que JDTools.
	static uint8_t pan990(const uint8_t _pan) { return uint8_t((std::min<unsigned>(_pan, 60) * 5 + 1) / 3); }

	std::vector<uint8_t> Multi::convertir(const unsigned _zona, const std::vector<uint8_t>& _o) const
	{
		if(_zona == Kit)
		{
			SpecialSetup800 s8;
			std::memcpy(&s8, _o.data(), sizeof(s8));
			SpecialSetup990 s9{};
			ConvertSetup800To990(s8, s9);
			if(m_placa.datosParte(Placa::ParteSpecial).salida)
				for(auto& t : s9.keys)
					t.effectMode = 0;
			const auto* b = reinterpret_cast<const uint8_t*>(&s9);
			return {b, b + sizeof(s9)};
		}
		if(_zona != Ajustes)
		{
			Patch800 p8;
			std::memcpy(&p8, _o.data(), sizeof(p8));
			Patch990 p9{};
			ConvertPatch800To990(p8, p9);
			auto* todo = reinterpret_cast<uint8_t*>(&p9);
			std::fill_n(todo + GrupoA, 4, uint8_t(0));
			const auto* b = reinterpret_cast<const uint8_t*>(&p9);
			return {b, b + sizeof(p9)};
		}

		std::vector<uint8_t> r(sx::PerfSize);
		std::copy_n("GD-800 MULTI    ", 16, r.begin());
		// 16: qué parte manda en el sincronismo, y 17 a 24: voces reservadas. El 800 no tiene ninguna
		// de las dos cosas.
		const auto* e = &_o[Placa::Partes * 5];
		std::copy_n(e + 7, 5, &r[25]);		// chorus
		const uint8_t delay[] = {0, 0, e[0], e[1], 0, e[2], e[3], 0, e[4], e[5], e[6]};	// el 990 usa dos bytes por tiempo
		std::copy_n(delay, sizeof(delay), &r[30]);
		std::copy_n(e + 12, 6, &r[41]);		// reverb
		for(unsigned p = 0; p < 8; ++p)
		{
			auto* q = &r[InicioPartes + p * TamParte990];
			const bool ritmo = p == ParteRitmo;
			const auto* d = &_o[(ritmo ? Placa::ParteSpecial - 1 : std::min(p, 4u)) * 5];
			const bool directa = d[2] != 0;	// esa salida no pasa por los efectos
			const uint8_t parte[] = {uint8_t(p < 5 || ritmo), uint8_t(ritmo ? Placa::ParteSpecial - 1 : p), 0, 0,
				d[0], pan990(d[1]), 48, 50, 0, uint8_t(directa ? 0 : d[3]), d[4], 0};
			std::copy_n(parte, sizeof(parte), q);
		}
		return r;
	}

	bool Multi::falta(const Zona& _z, const size_t _i) const
	{
		return _z.donde[_i] && !_z.rechazado[_i] && m_jade.sram()[_z.donde[_i]] != _z.quiero[_i];
	}

	void Multi::contar(Zona& _z) const
	{
		_z.faltan = 0;
		for(size_t i = 0; i < _z.quiero.size(); ++i)
			_z.faltan += falta(_z, i);
		if(_z.faltan > Bastante)
			_z.cargando = true;
		else if(!_z.faltan)
			_z.cargando = false;
	}

	// Pocos bytes sueltos van en mensajes cortos, que JADE trata como una edición. Si no, un tramo largo.
	bool Multi::mandarTramo(Zona& _z)
	{
		size_t desde = 0;
		while(desde < _z.quiero.size() && !falta(_z, desde))
			++desde;
		if(desde == _z.quiero.size())
			return false;
		const auto ultimo = [&](const size_t _tope)
		{
			size_t fin = desde + 1;
			for(size_t i = desde; i < std::min(desde + _tope, _z.quiero.size()) && _z.donde[i]; ++i)	// sin pisar lo que no se toca
				if(falta(_z, i))
					fin = i + 1;
			return fin - desde;
		};
		auto largo = ultimo(TramoCorto);
		if(_z.faltan > Bastante)
			largo = ultimo(TramoLargo);
		const bool otraVez = m_vuelo.zona == &_z && m_vuelo.desde == desde;
		if(!otraVez)
			m_veces = 0;
		m_mandar(sx::buildDT1(_z.direccion + uint32_t(desde), &_z.quiero[desde], largo));
		m_vuelo = {&_z, desde, largo, 0};
		return true;
	}

	void Multi::atender()
	{
		++m_ms;
		bool cambio = false;
		for(unsigned n = 0; n < Zonas; ++n)
		{
			auto& z = m_zonas[n];
			auto ahora = leer(n);
			const bool quieto = ahora == z.anterior;	// si no, el 800 puede estar a mitad de una copia
			z.anterior = std::move(ahora);
			if(!quieto || z.anterior == z.origen)
				continue;
			// Todo lo que viaja por MIDI es de 7 bits: otra cosa es que el 800 todavía está arrancando
			if(std::any_of(z.anterior.begin(), z.anterior.end(), [](const uint8_t _b) { return _b > 0x7F; }))
				continue;
			if(n == Ajustes)	// la salida de la Special Part cambia también el kit
				m_zonas[Kit].origen.clear();
			z.origen = z.anterior;
			z.quiero = convertir(n, z.origen);
			z.rechazado.assign(z.quiero.size(), false);
			contar(z);
			cambio = true;
		}

		if(m_vuelo.zona)
		{
			auto& z = *m_vuelo.zona;
			bool llego = true;
			for(size_t i = m_vuelo.desde; i < m_vuelo.desde + m_vuelo.largo; ++i)
				llego &= !falta(z, i);
			if(!llego && ++m_vuelo.ms < EsperaTramo)
				return;
			if(!llego && ++m_veces >= Intentos)		// un valor que el 990 no admite
				for(size_t i = m_vuelo.desde; i < m_vuelo.desde + m_vuelo.largo; ++i)
					if(falta(z, i))
						z.rechazado[i] = true;
			if(llego)
				m_vuelo.zona = nullptr;
			contar(z);
		}
		else if(!cambio && m_ms % CadaCuanto)
			return;
		else
			for(auto& z : m_zonas)
				contar(z);

		// Primero lo que hace falta para tocar ya
		const auto elegida = m_placa.parte();
		for(const unsigned n : {Ajustes, elegida, 1u, 2u, 3u, 4u, 5u, Kit})
			if(m_zonas[n].faltan && mandarTramo(m_zonas[n]))
				return;
		m_vuelo = {};
	}

	bool Multi::lista(const unsigned _parte) const
	{
		const auto& a = m_zonas[Ajustes];
		if(a.quiero.empty() || a.cargando)
			return false;
		return _parte == Kit ? !m_zonas[Kit].quiero.empty() : !m_zonas[_parte].quiero.empty() && !m_zonas[_parte].cargando;
	}

	bool Multi::teclaLista(const uint8_t _nota) const
	{
		const auto& k = m_zonas[Kit];
		if(_nota < Placa::TeclaGrave || _nota > Placa::TeclaAguda || k.quiero.empty())
			return false;
		const auto desde = ComunKit + size_t(_nota - Placa::TeclaGrave) * TamTecla990;
		size_t faltan = 0;
		for(size_t i = desde; i < desde + TamTecla990; ++i)
			faltan += falta(k, i);
		return faltan <= TramoCorto;	// con uno o dos bytes distintos se la está editando
	}

	bool Multi::completo() const
	{
		return std::all_of(m_zonas.begin(), m_zonas.end(), [](const Zona& _z) { return !_z.quiero.empty() && !_z.faltan; });
	}
}
