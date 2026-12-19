// Consola de prueba: arranca el firmware del JD-800 y muestra el LCD.
// Licencia: GPL v3.
#include "placa.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <iterator>
#include <stdexcept>

#ifdef _WIN32
extern "C" __declspec(dllimport) int __stdcall SetConsoleOutputCP(unsigned);
#endif

using namespace jd800;

static void mostrar(const Placa& _p)
{
	printf("\n%6.2f s   +------------------------+   +------------------+\n", double(_p.ms()) / 1000.0);
	for(unsigned l = 0; l < 2; ++l)
		printf("           | %s |   | %s |\n", _p.pantalla(0, l).c_str(), _p.pantalla(1, l).c_str());
	printf("           +------------------------+   +------------------+\n");
}

static void diagnostico(Placa& _p)
{
	auto& n = _p.nucleo();
	printf("\nTareas (número, estado, espera, dónde quedó, pila sin usar)\n");
	for(unsigned i = 0; i < Nucleo::Tareas; ++i)
	{
		const auto e = n.estado(i);
		if(e.existe)
			printf("  %2u  %-9s  %02X  %X:%04X  %u\n", i, e.suspendida ? "suspendida" : e.lista ? "lista" : "espera", e.espera, e.pc >> 16, e.pc & 0xFFFF, e.pilaLibre);
	}
	printf("Llamadas:");
	for(unsigned i = 0; i < 16; ++i)
		if(n.llamadas(i))
			printf("  #%u x%u", i, n.llamadas(i));
	printf("  (sin implementar: %u)\n", n.llamadasDesconocidas());
	printf("Mensajes al motor de voces: %u\n", unsigned(_p.mensajesVoces().size()));
	for(const auto& m : _p.mensajesVoces())
		printf("  %6llu ms  evento %u  nota %02X%02X %02X%02X  función %02X (%02X %02X %02X)\n", (unsigned long long)m.ms, m.evento,
			m.datos[6], m.datos[7], m.datos[8], m.datos[9], m.datos[0x1A], m.datos[0x1B], m.datos[0x1C], m.datos[0x1D]);
	const auto lista = [](const char* _t, const std::map<uint32_t, uint32_t>& _m)
	{
		printf("%s", _t);
		for(const auto& [d, c] : _m)
			printf(" %X:%04X x%u", d >> 16, d & 0xFFFF, c);
		printf("\n");
	};
	lista("Lecturas sin chip:", _p.lecturasSinChip());
	lista("Escrituras sin chip:", _p.escriturasSinChip());
}

int main(const int _argc, char** _argv)
{
#ifdef _WIN32
	SetConsoleOutputCP(65001);
#endif
	if(_argc < 2)
	{
		printf("Uso: jd800_consola <firmware> [segundos] [--prueba] [--detalle]\n"
			"  --prueba   entra al modo de prueba de fábrica, que muestra la versión\n"
			"  --detalle  lista tareas, llamadas y accesos a chips que faltan\n");
		return 2;
	}
	unsigned segundos = 10;
	bool detalle = false, prueba = false;
	for(int i = 2; i < _argc; ++i)
	{
		if(!strcmp(_argv[i], "--detalle"))
			detalle = true;
		else if(!strcmp(_argv[i], "--prueba"))
			prueba = true;
		else
			segundos = unsigned(atoi(_argv[i]));
	}

	struct Toque { uint64_t ms; uint8_t boton; bool apretado; const char* texto; };
	std::vector<Toque> toques = {
		{3500, Placa::BotonConfirmar, true, "Aprieto el botón que confirma"},
		{3600, Placa::BotonConfirmar, false, nullptr}};
	if(prueba)
	{
		toques.push_back({5000, Placa::BotonMulti, true, "Aprieto MULTI"});
		toques.push_back({5100, Placa::BotonMulti, false, nullptr});
		toques.push_back({6000, Placa::BotonPrueba1, true, "Aprieto la combinación del modo de prueba"});
		toques.push_back({6050, Placa::BotonPrueba2, true, nullptr});
		toques.push_back({6100, Placa::BotonPrueba3, true, nullptr});
		toques.push_back({6300, Placa::BotonPrueba3, false, nullptr});
		toques.push_back({6350, Placa::BotonPrueba2, false, nullptr});
		toques.push_back({6400, Placa::BotonPrueba1, false, nullptr});
	}
	try
	{
		std::ifstream f(_argv[1], std::ios::binary);
		if(!f)
			throw std::runtime_error("No pude abrir el firmware");
		Placa p(std::vector<uint8_t>(std::istreambuf_iterator<char>(f), {}));
		uint64_t visto = p.cambiosLcd();
		bool pendiente = false;
		// Se muestra la pantalla cuando deja de cambiar por 100 ms
		unsigned quieta = 0;
		while(p.ms() < uint64_t(segundos) * 1000 && !p.nucleo().error())
		{
			while(!toques.empty() && p.ms() >= toques.front().ms)
			{
				if(toques.front().texto)
					printf("\n%6.2f s   >> %s\n", double(p.ms()) / 1000.0, toques.front().texto);
				p.boton(toques.front().boton, toques.front().apretado);
				toques.erase(toques.begin());
			}
			p.correr(10);
			if(p.cambiosLcd() != visto)
			{
				visto = p.cambiosLcd();
				pendiente = true;
				quieta = 0;
			}
			else if(pendiente && ++quieta >= 10)
			{
				mostrar(p);
				pendiente = false;
			}
		}
		if(pendiente)
			mostrar(p);
		if(detalle || p.nucleo().error())
			diagnostico(p);
		if(p.nucleo().error())
		{
			printf("\nERROR: %s\n", p.nucleo().textoError().c_str());
			return 1;
		}
	}
	catch(const std::exception& e)
	{
		printf("ERROR: %s\n", e.what());
		return 1;
	}
	return 0;
}
