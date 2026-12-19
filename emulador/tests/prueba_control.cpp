// Prueba de control: SysEx y panel contra el firmware real, que se lee en el momento.
// Licencia: GPL v3.
#include "midi_windows.h"
#include "placa.h"

#include <algorithm>
#include <cstdio>
#include <exception>
#include <fstream>
#include <iterator>

using namespace jd800;
using Bytes = std::vector<uint8_t>;

static int g_fallas = 0;

static void probar(const char* _nombre, const bool _bien)
{
	printf("%s  %s\n", _bien ? "bien " : "FALLA", _nombre);
	g_fallas += !_bien;
}

// F0 41 unidad 3D comando cuerpo suma F7
static Bytes sysex(const uint8_t _comando, const Bytes& _cuerpo, const uint8_t _unidad = 0x10)
{
	Bytes m{0xF0, 0x41, _unidad, 0x3D, _comando};
	unsigned suma = 0;
	for(const auto b : _cuerpo)
	{
		m.push_back(b);
		suma += b;
	}
	m.push_back(uint8_t((128 - suma % 128) % 128));
	m.push_back(0xF7);
	return m;
}

static void mandar(Placa& _p, const Bytes& _m)
{
	for(const auto b : _m)
		_p.midiEntrada(b);
	_p.correr(_m.size() / 3 + 100);
}

int main(const int _argc, char** _argv)
{
	if(_argc < 2)
		return 2;
	try
	{
		std::ifstream f(_argv[1], std::ios::binary);
		Placa p(Bytes(std::istreambuf_iterator<char>(f), {}));
		Bytes salida;
		p.midiSalida() = [&](const uint8_t _b) { if(_b < 0xF8) salida.push_back(_b); };
		p.correr(3500);
		p.boton(Placa::BotonConfirmar, true);
		p.correr(100);
		p.boton(Placa::BotonConfirmar, false);
		p.correr(1500);
		probar("cargó el patch de fábrica", p.pantalla(0, 1).find("Millennium") != std::string::npos);

		const auto cutoff = [&](const unsigned _tone) { return unsigned(p.parametroTone(_tone, Placa::ParamCutoff)); };
		const auto otros = cutoff(1) * 10000 + cutoff(2) * 100 + cutoff(3);

		mandar(p, sysex(0x12, {0x00, 0x01, 0x05, 12}));
		probar("SysEx cambia el cutoff del tone A", cutoff(0) == 12);
		probar("y no toca los otros tones", cutoff(1) * 10000 + cutoff(2) * 100 + cutoff(3) == otros);

		mandar(p, sysex(0x12, {0x00, 0x01, 0x05, 80}, 0x11));
		probar("ignora lo que va a otra unidad", cutoff(0) == 12);

		// Así es el firmware (0x110D4): avisa que la suma está mal y aplica el dato igual
		auto roto = sysex(0x12, {0x00, 0x01, 0x05, 80});
		++roto[roto.size() - 2];
		mandar(p, roto);
		probar("una suma equivocada no frena el dato", cutoff(0) == 80);
		printf("       %s | %s\n", p.pantalla(1, 0).c_str(), p.pantalla(1, 1).c_str());

		// Canal, dato, dato; después sin repetir el canal; y un byte de reloj en el medio
		ArmadorMidi a;
		std::vector<Bytes> armados;
		for(const int x : {0x90, 0x3C, 0x40, 0x3E, 0xFE, 0x41, 0xC0, 0x05, 0xF0, 0x41, 0xF7, 0x10})
			if(auto m = a.agregar(uint8_t(x)); !m.empty())
				armados.push_back(m);
		probar("arma los mensajes de salida", armados == std::vector<Bytes>{{0x90, 0x3C, 0x40}, {0xFE}, {0x90, 0x3E, 0x41}, {0xC0, 0x05}, {0xF0, 0x41, 0xF7}});

		p.slider(Placa::SliderCutoff, 20);
		p.slider(Placa::SliderCutoff, 127);
		p.correr(300);
		probar("el slider muestra el cutoff en el LCD", p.pantalla(1, 0).find("TVF:Cutoff freq") != std::string::npos);
		mandar(p, sysex(0x12, {0x00, 0x01, 0x05, 34}));
		p.correr(300);
		probar("el cambio por SysEx se ve en el LCD", p.pantalla(1, 1).find("34") != std::string::npos);
		printf("       %s | %s\n", p.pantalla(1, 0).c_str(), p.pantalla(1, 1).c_str());

		salida.clear();
		mandar(p, sysex(0x11, {0x00, 0x01, 0x05, 0x00, 0x00, 0x01}));
		probar("contesta un pedido de datos", salida == sysex(0x12, {0x00, 0x01, 0x05, 34}));
		salida.clear();
		mandar(p, sysex(0x11, {0x00, 0x00, 0x00, 0x00, 0x03, 0x00}));
		p.correr(1000);
		probar("manda el patch entero", salida.size() >= 384 + 10 && salida.back() == 0xF7);
		printf("       %u bytes, empieza con", unsigned(salida.size()));
		for(size_t i = 0; i < salida.size() && i < 10; ++i)
			printf(" %02X", salida[i]);
		printf("\n");

		unsigned iguales = 0;
		for(unsigned i = 0; i < 64; ++i)
		{
			mandar(p, {0xC0, uint8_t(i)});
			p.correr(300);
			salida.clear();
			mandar(p, sysex(0x11, {0x00, 0x00, 0x00, 0x00, 0x03, 0x00}));
			p.correr(300);
			Bytes datos;	// cada mensaje: F0 41 10 3D 12, dirección de 3, datos, suma, F7
			for(size_t desde = 0; desde < salida.size();)
			{
				const auto fin = size_t(std::find(salida.begin() + ptrdiff_t(desde), salida.end(), uint8_t(0xF7)) - salida.begin());
				if(fin >= salida.size() || fin < desde + 10)
					break;
				datos.insert(datos.end(), salida.begin() + ptrdiff_t(desde) + 8, salida.begin() + ptrdiff_t(fin) - 1);
				desde = fin + 1;
			}
			iguales += datos == p.patchEdicion();
		}
		probar("el patch leído de la memoria es el que manda el firmware, en los 64", iguales == 64);
		probar("sin errores del núcleo", !p.nucleo().error());
	}
	catch(const std::exception& e)
	{
		printf("ERROR: %s\n", e.what());
		return 1;
	}
	return g_fallas ? 1 : 0;
}
