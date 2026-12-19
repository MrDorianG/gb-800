// Criterio de la fase 6: los 64 patches internos suenan sin colgarse.
// Uso: prueba_patches <firmware 800> <carpeta ROMs 990> [carpeta donde dejar un WAV por patch]
// Licencia: GPL v3.
#include "banco.h"

#include "JD-800.hpp"

#include <cstring>
#include <filesystem>
#include <set>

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
		if(_argc > 3)
			std::filesystem::create_directories(_argv[3]);

		printf("\n patch               tones      ondas   nivel   pico    cola\n");
		unsigned sonaron = 0, completos = 0, apagados = 0, limpios = 0;
		for(int i = 0; i < 64; ++i)
		{
			b.midi({0xC0, i});
			b.correr(250);
			const bool llego = b.esperar();
			b.correr(200);
			Patch800 p;
			const auto bytes = placa.patchEdicion();
			std::memcpy(&p, bytes.data(), sizeof(p));
			const Tone800* tones[] = {&p.toneA, &p.toneB, &p.toneC, &p.toneD};
			const uint8_t* zonas = &p.common.keyRangeLowA;

			// Nota 60: tiene que encender una voz por tone activo, cada una con su onda
			b.audio.clear();
			if(p.common.portamentoSW)	// la nota parte de la altura de la anterior: que sea la misma
			{
				b.midi({0x90, 60, 100});
				b.correr(1000);
				b.midi({0x80, 60, 64});
				b.correr(1500);
			}
			// Las voces viejas, ya mudas, siguen con su LFO: si la altura ya se movía sola, que se mueva no dice nada
			std::array<bool, 24> inquieta{};
			auto antes = voces(puente);
			for(int k = 0; k < 10; ++k)
			{
				b.correr(30);
				const auto otra = voces(puente);
				for(unsigned v = 0; v < 24; ++v)
					inquieta[v] |= cambio(antes[v], otra[v]);
				antes = otra;
			}
			b.audio.clear();
			b.midi({0x90, 60, 100});
			b.correr(25);
			const auto despues = voces(puente);
			std::multiset<std::pair<uint32_t, uint32_t>> pedidas, hay;
			std::string letras;
			for(unsigned t = 0; t < 4; ++t)
			{
				const bool activo = (p.common.layerTone >> t & 1) && zonas[2 * t] <= 60 && 60 <= zonas[2 * t + 1];
				letras += activo ? char('A' + t) : '-';
				if(!activo)
					continue;
				const auto m = muestraPara(roms.ondas, tones[t]->wg.waveformMSB * 128 + tones[t]->wg.waveformLSB, 60 + tones[t]->wg.pitchCoarse - 48);
				pedidas.insert({m.loop, m.fin});
			}
			// Una voz que cambió de muestra es una nota nueva, y tiene que ser de las pedidas.
			// Si sólo cambió de altura puede ser una vieja: cuenta nada más que si hace falta.
			bool sobra = false;
			auto faltan = pedidas;
			for(const bool mismaMuestra : {false, true})
				for(unsigned v = 0; v < 24; ++v)
				{
					if((antes[v].loop == despues[v].loop && antes[v].fin == despues[v].fin) != mismaMuestra)
						continue;
					if(mismaMuestra && (inquieta[v] || !cambio(antes[v], despues[v])))
						continue;
					const std::pair m{despues[v].loop, despues[v].fin};
					if(const auto it = faltan.find(m); it != faltan.end())
						faltan.erase(it);
					else if(mismaMuestra)
						continue;
					else
						sobra = true;
					hay.insert(m);
				}
			const bool ondas = faltan.empty() && !sobra;

			b.correr(975);
			b.midi({0x80, 60, 64});
			b.correr(300);
			for(const int n : {48, 60, 64, 67})
				b.midi({0x90, n, 100});
			b.correr(2000);
			const double suena = nivel(b.audio, 0, b.ahora());
			for(const int n : {48, 60, 64, 67})
				b.midi({0x80, n, 64});
			const auto fin = b.ahora();
			double cola = -1;
			for(int d = 1; d <= 150; ++d)
			{
				b.correr(100);
				if(nivel(b.audio, b.ahora() - 4410, 4410) < 0.0003)	// -70 dB: los efectos tienen un zumbido propio de hasta -77
				{
					cola = d / 10.0;
					break;
				}
			}
			float pico = 0;
			for(const auto x : b.audio)
				pico = std::max(pico, std::abs(x));
			sonaron += llego && suena > 0.001;
			completos += ondas;
			apagados += cola >= 0;
			limpios += pico < 0.999f;
			printf(" %c%d%d %.16s  %s  %u de %u %s  %.3f   %.2f   %4.1f s%s\n", 'I', i / 8 + 1, i % 8 + 1, p.common.name.data(), letras.c_str(),
				unsigned(hay.size()), unsigned(pedidas.size()), ondas ? "bien " : "MAL  ", suena, pico, cola, llego ? "" : "  NO LLEGÓ");
			if(!ondas)
			{
				for(const auto& [l, e] : pedidas) printf("       pedida %06X-%06X\n", l, e);
				for(const auto& [l, e] : hay) printf("       suena  %06X-%06X\n", l, e);
			}
			if(_argc > 3)
			{
				char n[32];
				snprintf(n, sizeof(n), "%02d.wav", i + 1);
				b.audio.resize(std::min(b.audio.size(), 2 * (fin + size_t(44100) * 3)));
				guardarWav((std::filesystem::path(_argv[3]) / n).string(), b.audio, Puente::Frecuencia);
			}
			if(cola < 0)	// que no ensucie al siguiente
			{
				b.midi({0xB0, 123, 0});
				b.correr(1000);
			}
		}
		printf("\n");
		probar("suenan: " + std::to_string(sonaron) + " de 64", sonaron == 64);
		probar("cada tone con su onda: " + std::to_string(completos) + " de 64", completos == 64);
		probar("se apagan al soltar: " + std::to_string(apagados) + " de 64", apagados == 64);
		probar("sin saturar: " + std::to_string(limpios) + " de 64", limpios == 64);
		probar("sin errores del núcleo", !placa.nucleo().error());
	}
	catch(const std::exception& e)
	{
		printf("ERROR: %s\n", e.what());
		return 1;
	}
	return g_fallas ? 1 : 0;
}
