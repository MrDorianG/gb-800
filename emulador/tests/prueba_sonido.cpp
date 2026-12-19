// Criterio de la fase 5: una nota MIDI produce audio con la onda correcta y afinada.
// Corren los dos firmwares reales, que se leen en el momento.
// Uso: prueba_sonido <firmware 800> <carpeta ROMs 990> [salida.wav]
// Licencia: GPL v3.
#include "banco.h"

int main(const int _argc, char** _argv)
{
	if(_argc < 3)
		return 2;
	try
	{
		std::ifstream f(_argv[1], std::ios::binary);
		Placa placa(Bytes(std::istreambuf_iterator<char>(f), {}));
		const auto roms = Roms990::leer(_argv[2]);
		Puente puente(placa, roms);
		Banco b{placa, puente, {}};
		arrancar(b);

		probar("el 990 recibió el patch I-11", b.esperar());
		unsigned iguales = 0;
		for(int i = 63; i >= 0; --i)
		{
			b.midi({0xC0, i});
			b.correr(250);
			const bool ok = b.esperar();
			iguales += ok;
			if(!ok)
				printf("       no llegó el patch %d\n", i + 1);
		}
		probar("los 64 patches de fábrica llegan enteros: " + std::to_string(iguales), iguales == 64);

		neutro(b);
		probar("el tone neutro llegó al 990", b.esperar());

		// Las 108 ondas, por los registros del chip
		unsigned bien = 0, afinadas = 0;
		double peor = 0;
		for(int onda = 0; onda < 108; ++onda)
		{
			b.editar(111, {0, onda});
			if(!b.esperar())
			{
				printf("       no llegó la onda %d\n", onda + 1);
				continue;
			}
			b.correr(150);	// el 990 retoca las voces anteriores hasta 80 ms después de una edición
			for(const int nota : {48, 60, 72})
			{
				const auto m = muestraPara(roms.ondas, onda, nota);
				const auto antes = voces(puente);
				b.midi({0x90, nota, 100});
				b.correr(25);
				const auto despues = voces(puente);
				unsigned nuevas = 0;
				Voz voz{};
				for(unsigned v = 0; v < 24; ++v)
					if(cambio(antes[v], despues[v]))
					{
						++nuevas;
						voz = despues[v];
					}
				const double cents = 1200 * std::log2(std::max(voz.paso, 1u) / 16384.0) - 100 * (nota - m.nota) - m.cents;
				const bool ok = nuevas == 1 && voz.loop == m.loop && voz.fin == m.fin;
				bien += ok;
				afinadas += ok && std::abs(cents) < 30;
				if(ok && std::abs(cents) < 100)
					peor = std::max(peor, std::abs(cents));
				if(!ok || std::abs(cents) >= 30)
					printf("       onda %d, nota %d: %u voces nuevas, %s, %+.1f cents\n", onda + 1, nota, nuevas, ok ? "muestra bien" : "MUESTRA MAL", cents);
				b.midi({0x80, nota, 64});
				b.correr(15);
			}
		}
		probar("muestra correcta en 108 ondas x 3 notas: " + std::to_string(bien) + " de 324", bien == 324);
		probar("afinadas a menos de 30 cents: " + std::to_string(afinadas) + " de 324, peor " + std::to_string(peor), afinadas == 324);

		// Syn Saw 1, por el sonido que sale
		b.editar(111, {0, 0});
		b.esperar();
		b.correr(300);
		b.audio.clear();
		for(const int nota : {36, 48, 57, 60, 69, 72, 84})
		{
			const auto inicio = b.ahora();
			b.midi({0x90, nota, 100});
			b.correr(500);
			const double esperada = 440 * std::pow(2, (nota - 69) / 12.0);
			const double hz = medir(b.audio, inicio + 8820, 11025, esperada);
			const double cents = 1200 * std::log2(hz / esperada);
			const double suena = nivel(b.audio, inicio + 8820, 11025);
			size_t demora = 0;
			while(demora < 22000 && std::abs(b.audio[2 * (inicio + demora)]) < 0.001f)
				++demora;
			b.midi({0x80, nota, 64});
			b.correr(400);
			const double queda = nivel(b.audio, b.ahora() - 2205, 2205);
			char t[160];
			snprintf(t, sizeof(t), "nota %d: %.2f Hz, %+.1f cents, demora %.1f ms, nivel %.3f, al soltar %.5f", nota, hz, cents, double(demora) / 44.1, suena, queda);
			probar(t, std::abs(cents) < 5 && suena > 0.01 && queda < suena / 100 && demora < 882);
		}

		// Controles
		const auto tocar = [&] { const auto i = b.ahora(); b.midi({0x90, 60, 100}); b.correr(400); return i; };
		const double do4 = 440 * std::pow(2, -9 / 12.0);
		b.midi({0xB0, 64, 127}); tocar(); b.midi({0x80, 60, 64}); b.correr(500);
		probar("el pedal sostiene la nota", nivel(b.audio, b.ahora() - 2205, 2205) > 0.01);
		b.midi({0xB0, 64, 0}); b.correr(500);
		probar("y la suelta", nivel(b.audio, b.ahora() - 2205, 2205) < 0.0005);

		for(const auto& [lsb, msb, semis] : {std::array{127, 127, 12}, {0, 0, -12}, {0, 64, 0}})
		{
			tocar();
			b.midi({0xE0, lsb, msb});
			b.correr(500);
			const double esperada = do4 * std::pow(2, semis / 12.0);
			const double cents = 1200 * std::log2(medir(b.audio, b.ahora() - 11025, 11025, esperada) / esperada);
			b.midi({0x80, 60, 64, 0xE0, 0, 64});
			b.correr(400);
			char t[80];
			snprintf(t, sizeof(t), "bender a %+d semitonos: %+.1f cents", semis, cents);
			probar(t, std::abs(cents) < 10);
		}

		tocar(); b.midi({0xB0, 123, 0}); b.correr(400);
		probar("cortar todas las notas", nivel(b.audio, b.ahora() - 2205, 2205) < 0.0005);
		b.midi({0x80, 60, 0});

		// El cutoff del 800 se oye
		const auto i1 = tocar(); const double abierto = nivel(b.audio, i1 + 8820, 8820);
		b.editar(133, {10}); b.correr(400);
		const double cerrado = nivel(b.audio, b.ahora() - 4410, 4410);
		b.midi({0x80, 60, 64});
		printf("       nivel con el filtro abierto %.4f, casi cerrado %.4f\n", abierto, cerrado);
		probar("editar el cutoff con la nota sonando la apaga", cerrado < abierto / 4);

		// Una nota pegada al cambio de patch no puede sonar con el patch anterior
		b.correr(300);
		b.midi({0xC0, 34});				// Ac.Piano 1
		b.correr(60);
		b.midi({0x90, 60, 100});
		b.correr(5);
		probar("la nota espera al patch nuevo", !puente.sincronizado());
		const auto i2 = b.ahora();
		b.correr(1200);
		double f2 = 0;
		for(size_t i = i2; i + 4410 < b.ahora(); i += 4410)
			f2 = std::max(f2, nivel(b.audio, i, 4410));
		probar("y después suena", puente.sincronizado() && f2 > 0.005);
		b.midi({0x80, 60, 64});
		b.correr(300);

		probar("sin errores del núcleo", !placa.nucleo().error());
		if(_argc > 3)
			probar(std::string("grabó ") + _argv[3], guardarWav(_argv[3], b.audio, Puente::Frecuencia));
	}
	catch(const std::exception& e)
	{
		printf("ERROR: %s\n", e.what());
		return 1;
	}
	return g_fallas ? 1 : 0;
}
