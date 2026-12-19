// Herramientas comunes de las pruebas de sonido: leer el chip, medir el audio, tocar.
// Licencia: GPL v3.
#pragma once

#include "puente.h"
#include "wav.h"

#include "jadeLib/jade.h"

#include <array>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <exception>
#include <iterator>
#include <string>

using namespace jd800;
using Bytes = std::vector<uint8_t>;

inline int g_fallas = 0;

inline bool probar(const std::string& _nombre, const bool _bien)
{
	printf("%s  %s\n", _bien ? "bien " : "FALLA", _nombre.c_str());
	g_fallas += !_bien;
	return _bien;
}

// Directorio de ondas, ver docs/ondas.md
struct Muestra { uint32_t loop, fin; int nota; double cents; };

inline Muestra muestraPara(const Bytes& _rom, const int _onda, const int _nota)
{
	const auto be = [&](size_t _d, int _n) { uint32_t v = 0; while(_n--) v = v << 8 | _rom[_d++]; return v; };
	const size_t onda = be(0x84, 4) + size_t(_onda) * 60;
	unsigned cual = 0;
	for(unsigned z = 0; z < 16 && be(onda + 28 + z * 2, 2) != 0xFFFF; ++z)
	{
		cual = be(onda + 28 + z * 2, 2);
		if(_nota <= _rom[onda + 12 + z])
			break;
	}
	const size_t m = be(0x80, 4) + size_t(cual) * 18;
	return {be(m + 4, 3), be(m + 7, 3), _rom[m + 13], (int(be(m + 14, 2)) - 1024 + int(be(m + 16, 2)) - 1024) / 10.0};
}

// Lo que el firmware del 990 le escribió al EP para una voz, leído por el puerto del propio chip
struct Voz { uint32_t loop, fin, paso, posicion; };

inline std::array<Voz, 24> voces(Puente& _p)
{
	auto& ep = _p.jade().ep();
	const auto antes = ep.saveHostPort();	// el firmware puede estar en medio de una escritura
	const auto leer = [&](const unsigned _voz, const uint16_t _reg)
	{
		ep.write(uint16_t(0x40 + _reg), 0);
		ep.write(uint16_t(0x41 + _reg), uint8_t(_voz));
		return uint32_t(ep.read(2)) << 24 | uint32_t(ep.read(3)) << 16 | uint32_t(ep.read(0)) << 8 | ep.read(1);
	};
	// Mismo empaquetado que al escribir: direcciones de 20 bits corridas uno, registros de 17 bits
	const auto dir = [](const uint32_t _v) { return ((_v >> 16) << 5 | (_v & 0xFFFF) >> 11) >> 1; };
	const auto reg = [](const uint32_t _v) { return (_v & 0x8000) << 1 | _v >> 16; };
	std::array<Voz, 24> r;
	for(unsigned v = 0; v < 24; ++v)
	{
		const auto banco = (reg(leer(v, 0x38)) >> 4 & 15) << 20;
		r[v] = {banco | dir(leer(v, 0x14)), banco | dir(leer(v, 0x10)), reg(leer(v, 0x2C)), banco | dir(leer(v, 0x18))};
	}
	ep.restoreHostPort(antes);
	return r;
}

// ¿Es otra nota? Las voces viejas pueden recibir un retoque de altura de menos de 1 cent: no cuenta.
inline bool cambio(const Voz& _a, const Voz& _b)
{
	if(_a.posicion >= _a.loop && _b.posicion < _b.loop)
		return true;	// estaba en el loop y volvió al ataque: arrancó de nuevo
	return _a.loop != _b.loop || _a.fin != _b.fin || std::abs(1200 * std::log2(std::max(_b.paso, 1u) / double(std::max(_a.paso, 1u)))) > 5;
}

// Altura por autocorrelación, a un tono y medio como mucho de _esperada
inline double medir(const std::vector<float>& _a, const size_t _desde, const size_t _n, const double _esperada)
{
	std::vector<double> x(_n);
	for(size_t i = 0; i < _n; ++i)
		x[i] = _a[2 * (_desde + i)] + _a[2 * (_desde + i) + 1];
	const int p0 = int(44100 / _esperada / 1.2), p1 = int(44100 / _esperada * 1.2) + 1;
	std::vector<double> c(size_t(p1) + 2);
	int mejor = p0;
	for(int p = p0 - 1; p <= p1 + 1; ++p)
	{
		double xy = 0, xx = 1e-20, yy = 1e-20;
		for(size_t i = 0; i + size_t(p) < _n; ++i)
		{
			const double a = x[i], b = x[i + size_t(p)];
			xy += a * b; xx += a * a; yy += b * b;
		}
		c[size_t(p)] = xy / std::sqrt(xx * yy);
		if(p >= p0 && p <= p1 && c[size_t(p)] > c[size_t(mejor)])
			mejor = p;
	}
	const double a = c[size_t(mejor) - 1], b = c[size_t(mejor)], d = c[size_t(mejor) + 1], curva = a - 2 * b + d;
	return 44100 / (mejor + (curva != 0 ? 0.5 * (a - d) / curva : 0));
}

inline double nivel(const std::vector<float>& _a, const size_t _desde, const size_t _n)
{
	double s = 0;
	for(size_t i = 2 * _desde; i < 2 * (_desde + _n); ++i)
		s += double(_a[i]) * _a[i];
	return std::sqrt(s / double(2 * _n));
}

struct Banco
{
	Placa& placa;
	Puente& puente;
	std::vector<float> audio;

	void correr(const unsigned _ms) { puente.correr(_ms, audio); }
	void midi(std::initializer_list<int> _b) { for(const auto b : _b) placa.midiEntrada(uint8_t(b)); }
	size_t ahora() const { return audio.size() / 2; }

	// Escribe en el patch en edición del 800, como lo haría un editor
	void editar(const int _dir, const std::vector<int>& _datos)
	{
		std::vector<int> cuerpo{0, _dir >> 7, _dir & 127};
		cuerpo.insert(cuerpo.end(), _datos.begin(), _datos.end());
		int suma = 0;
		midi({0xF0, 0x41, 0x10, 0x3D, 0x12});
		for(const auto b : cuerpo) { midi({b}); suma += b; }
		midi({(128 - suma % 128) % 128, 0xF7});
		correr(40);
	}
	bool esperar(const unsigned _ms = 1500)
	{
		for(unsigned i = 0; i < _ms; ++i)
		{
			if(puente.sincronizado())
				return true;
			correr(1);
		}
		return false;
	}
};

inline void arrancar(Banco& _b)
{
	_b.correr(3500);
	_b.placa.boton(Placa::BotonConfirmar, true);	// acepta los patches de fábrica
	_b.correr(100);
	_b.placa.boton(Placa::BotonConfirmar, false);
	_b.correr(1500);
}

// Un tone, sin efectos, sin modulación: todo lo que se oye es la onda
inline void neutro(Banco& _b)
{
	_b.editar(16, {100, 0, 127});					// nivel y zona del teclado del tone A
	_b.editar(25, {12, 12, 12, 0, 0, 0});			// bender de 12 semitonos; sin solo ni portamento
	_b.editar(33, {1, 1});							// sólo el tone A
	_b.editar(36, {15}); _b.editar(39, {15}); _b.editar(41, {15});	// ecualizador plano
	_b.editar(52, {0, 0, 0, 0, 0, 0, 0});			// efectos apagados
	_b.editar(96, {0, 1});
	_b.editar(98, {0, 0, 0, 0, 50, 0, 0, 0, 0, 0, 50, 0});			// LFOs
	_b.editar(110, {0, 0, 0, 48, 50, 0, 12, 1, 0, 50, 50, 0, 0});	// onda y afinación
	_b.editar(123, {50, 10, 10, 50, 0, 50, 0, 0, 50});				// envolvente de altura plana
	_b.editar(132, {2, 100, 0, 10, 50, 0, 50, 50});					// filtro abierto
	_b.editar(140, {50, 10, 10, 0, 100, 0, 100, 0, 100, 0, 0});
	_b.editar(151, {1, 60, 10, 100, 50, 0, 50});
	_b.editar(158, {50, 10, 10, 0, 100, 0, 100, 0, 100, 10});
}
