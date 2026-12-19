// Resistencia: alguien toca, cambia de patch y mueve todo sin parar. No se tiene que colgar
// ningún sinte, ni quedar notas pegadas, ni perderse un patch.
// Uso: prueba_larga <firmware 800> <carpeta ROMs 990> [minutos] [semilla]
// Licencia: GPL v3.
#include "banco.h"

#include <chrono>
#include <random>
#include <set>

int main(const int _argc, char** _argv)
{
	if(_argc < 3)
		return 2;
	const int minutos = _argc > 3 ? atoi(_argv[3]) : 3;
	std::mt19937 azar(_argc > 4 ? unsigned(atoi(_argv[4])) : 800u);
	const auto dado = [&](const int _n) { return int(azar() % unsigned(_n)); };
	try
	{
		std::ifstream f(_argv[1], std::ios::binary);
		Placa placa(Bytes(std::istreambuf_iterator<char>(f), {}));
		Puente puente(placa, Roms990::leer(_argv[2]));
		Banco b{placa, puente, {}};
		arrancar(b);

		unsigned notas = 0, patches = 0, ediciones = 0, controles = 0, revisiones = 0, pegadas = 0, perdidos = 0, mudos = 0;
		float pico = 0;
		const auto reloj = std::chrono::steady_clock::now();
		for(int m = 0; m < minutos * 6; ++m)	// tandas de 10 s
		{
			std::set<int> sonando;
			for(unsigned ms = 0; ms < 8000;)
			{
				const int que = dado(100);
				if(que < 60)
				{
					const int n = 36 + dado(49);
					if(sonando.erase(n))
						b.midi({dado(2) ? 0x80 : 0x90, n, 0});	// las dos maneras de soltar
					else
					{
						b.midi({0x90, n, 1 + dado(127)});
						sonando.insert(n);
						++notas;
					}
				}
				else if(que < 68) { b.midi({0xC0, dado(64)}); ++patches; }
				else if(que < 85)	// cualquier parámetro de los tones que vaya de 0 a 100
				{
					static constexpr int seguros[] = {37, 38, 47, 48, 50, 58, 65, 66, 69, 70, 71};
					const int dir = 96 + 72 * dado(4) + seguros[dado(11)], valor = dado(101);
					b.midi({0xF0, 0x41, 0x10, 0x3D, 0x12, 0, dir >> 7, dir & 127, valor, (256 - (dir >> 7) - (dir & 127) - valor) & 127, 0xF7});
					++ediciones;
				}
				else if(que < 90) b.midi({0xE0, dado(128), dado(128)});
				else if(que < 94) b.midi({0xB0, 1, dado(128)});
				else if(que < 97) b.midi({0xD0, dado(128)});
				else b.midi({0xB0, 64, dado(2) * 127});
				controles += que >= 85;
				const unsigned espera = dado(4) ? unsigned(dado(120)) : 0;	// a veces, todo junto
				b.correr(espera);
				ms += espera + 1;
			}
			for(const auto x : b.audio)
				pico = std::max(pico, std::abs(x));
			b.audio.clear();

			// Se levantan las manos: tiene que quedar en silencio y responder
			for(const int n : sonando)
				b.midi({0x80, n, 0});
			b.midi({0xB0, 64, 0, 0xB0, 1, 0, 0xE0, 0, 64, 0xD0, 0});
			const int i = dado(64);
			b.midi({0xC0, i});
			b.correr(600);
			perdidos += !b.esperar(2000);
			b.correr(500);
			bool silencio = false;
			for(int k = 0; k < 200 && !silencio; ++k)
			{
				b.correr(100);
				silencio = nivel(b.audio, b.ahora() - 4410, 4410) < 0.0005;
			}
			pegadas += !silencio;
			b.audio.clear();
			b.midi({0x90, 60, 100});
			b.correr(1500);
			mudos += nivel(b.audio, 0, b.ahora()) < 0.0005;
			b.midi({0x80, 60, 0});
			b.correr(300);
			b.audio.clear();
			++revisiones;
			if(placa.nucleo().error())
			{
				printf("       %s\n", placa.nucleo().textoError().c_str());
				break;
			}
		}
		const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - reloj).count();
		printf("       %.1f minutos emulados en %.0f s: %u notas, %u cambios de patch, %u ediciones, %u controles, pico %.2f\n",
			double(placa.ms()) / 60000, s, notas, patches, ediciones, controles, pico);
		printf("       programa de efectos dañado y recargado: %u veces (ver Puente::atenderEfectos)\n", puente.recargas());
		const auto r = " (" + std::to_string(revisiones) + " revisiones)";
		probar("notas pegadas: " + std::to_string(pegadas) + r, pegadas == 0);
		probar("patches perdidos: " + std::to_string(perdidos) + r, perdidos == 0);
		probar("veces que quedó mudo: " + std::to_string(mudos) + r, mudos == 0);
		probar("sin errores del núcleo", !placa.nucleo().error());
		probar("el LCD sigue vivo: " + placa.pantalla(0, 1), placa.pantalla(0, 1).rfind("I-", 0) == 0);
	}
	catch(const std::exception& e)
	{
		printf("ERROR: %s\n", e.what());
		return 1;
	}
	return g_fallas ? 1 : 0;
}
