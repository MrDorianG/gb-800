// Cada parte del motor de sonido responde a su parámetro del JD-800:
// 24 voces, filtro, envolventes, LFOs, controles y los siete efectos.
// Uso: prueba_sinte <firmware 800> <carpeta ROMs 990>
// Licencia: GPL v3.
#include "banco.h"

#include <functional>
#include <set>

// Direcciones en el patch. Tone A: 96 + campo.
enum Campo { Lfo1 = 98, LfoPitch = 119, Palanca = 121, AfterMod = 122, Filtro = 132, EnvFiltro = 140, Tva = 151, EnvTva = 158 };

static double decibeles(const double _a, const double _b) { return 20 * std::log10(std::max(_a, 1e-9) / std::max(_b, 1e-9)); }

// Amplitud de una frecuencia, con ventana, en el canal izquierdo
static double armonico(const std::vector<float>& _a, const size_t _desde, const size_t _n, const double _hz)
{
	double re = 0, im = 0;
	for(size_t i = 0; i < _n; ++i)
	{
		const double v = 2 * _a[2 * (_desde + i)] * (0.5 - 0.5 * std::cos(6.283185307 * double(i) / double(_n)));
		re += v * std::cos(6.283185307 * _hz * double(i) / 44100);
		im += v * std::sin(6.283185307 * _hz * double(i) / 44100);
	}
	return std::sqrt(re * re + im * im) / double(_n);
}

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
		neutro(b);
		char t[200];
		const double do4 = 440 * std::pow(2, -9 / 12.0);

		const auto preparar = [&] { b.esperar(); b.correr(200); };
		// Toca un Do y devuelve dónde empezó
		const auto tocar = [&](const unsigned _ms, const unsigned _despues = 500)
		{
			const auto i = b.ahora();
			b.midi({0x90, 60, 100});
			b.correr(_ms);
			b.midi({0x80, 60, 64});
			b.correr(_despues);
			return i;
		};
		// Cuánto se mueve la altura de la nota que está sonando, en cents
		const auto vaiven = [&](const unsigned _ms, const std::function<void()>& _antes = {})
		{
			const auto viejas = voces(puente);
			b.midi({0x90, 60, 100});
			b.correr(30);
			const auto nuevas = voces(puente);
			unsigned v = 0;
			while(v < 23 && !cambio(viejas[v], nuevas[v]))
				++v;
			if(_antes)
				_antes();
			b.correr(100);
			uint32_t bajo = ~0u, alto = 0;
			for(unsigned i = 0; i < _ms; i += 5)
			{
				const auto paso = voces(puente)[v].paso;
				bajo = std::min(bajo, paso);
				alto = std::max(alto, paso);
				b.correr(5);
			}
			b.midi({0x80, 60, 64});
			b.correr(300);
			return 1200 * std::log2(double(alto) / std::max(bajo, 1u));
		};

		// --- Afinación general ---
		for(const int valor : {70, 30, 50})
		{
			b.midi({0xF0, 0x41, 0x10, 0x3D, 0x12, 2, 0, 0, valor, 128 - valor - 2, 0xF7});
			b.correr(400);
			b.placa.boton(Placa::BotonTune, true);	// el propio 800 dice cuántos Hz son
			b.correr(80);
			b.placa.boton(Placa::BotonTune, false);
			b.correr(300);
			double la = 0;
			for(int k = 0; k < 40 && la == 0; ++k)	// el número parpadea: se espera a que esté encendido
			{
				b.correr(50);
				const auto lcd = placa.pantalla(0, 1);
				if(const auto donde = lcd.find("Hz"); donde != std::string::npos && donde >= 5)
					la = atof(lcd.substr(donde - 5, 5).c_str());
			}
			b.placa.boton(Placa::BotonExit, true);
			b.correr(80);
			b.placa.boton(Placa::BotonExit, false);
			b.correr(200);
			const auto i = tocar(500);
			const double hz = medir(b.audio, i + 8820, 11025, do4) * std::pow(2, 9 / 12.0);
			snprintf(t, sizeof(t), "Master Tune en %d: La a %.2f Hz, el LCD del 800 dice %.1f", valor, hz, la);
			probar(t, std::abs(hz - la) < 0.3);
		}

		// --- 24 voces ---
		{
			b.correr(500);
			for(int n = 0; n < 24; ++n)
				b.midi({0x90, 40 + n, 100});
			b.correr(300);
			const auto afinadas = [&](const int _desde, const int _hasta)
			{
				const auto v = voces(puente);
				std::set<int> notas;
				for(const auto& x : v)
					for(int n = _desde; n < _hasta; ++n)
					{
						const auto m = muestraPara(roms.ondas, 0, n);
						if(x.fin == m.fin && std::abs(1200 * std::log2(x.paso / 16384.0) - 100 * (n - m.nota) - m.cents) < 10)
							notas.insert(n);
					}
				return notas;
			};
			const auto todas = afinadas(40, 64);
			snprintf(t, sizeof(t), "24 notas a la vez: %u voces afinadas", unsigned(todas.size()));
			probar(t, todas.size() == 24);
			b.midi({0x90, 64, 100});
			b.correr(100);
			const auto robadas = afinadas(40, 65);
			snprintf(t, sizeof(t), "la nota 25 suena y reemplaza a una sola: quedan %u", unsigned(robadas.size()));
			probar(t, robadas.size() == 24 && robadas.count(64));
			for(int n = 0; n < 25; ++n)
				b.midi({0x80, 40 + n, 64});
			b.correr(500);
			probar("todas se apagan", nivel(b.audio, b.ahora() - 2205, 2205) < 0.0003);
		}

		// --- Filtro: fundamental contra armónico 20 ---
		{
			const auto medirFiltro = [&](const int _modo, const int _cutoff, const int _reso)
			{
				b.editar(Filtro, {_modo, _cutoff, _reso});
				preparar();
				const auto i = tocar(600);
				return std::pair{armonico(b.audio, i + 8820, 16384, do4), armonico(b.audio, i + 8820, 16384, do4 * 20)};
			};
			const auto [g0, a0] = medirFiltro(2, 100, 0);
			const auto [g1, a1] = medirFiltro(2, 45, 0);
			const auto [g2, a2] = medirFiltro(0, 70, 0);
			const auto [g3, a3] = medirFiltro(1, 60, 0);
			const auto [g4, a4] = medirFiltro(2, 45, 90);
			printf("       graves/agudos en dB contra el filtro abierto: LPF %.0f/%.0f  HPF %.0f/%.0f  BPF %.0f/%.0f  LPF con resonancia %.0f/%.0f\n",
				decibeles(g1, g0), decibeles(a1, a0), decibeles(g2, g0), decibeles(a2, a0), decibeles(g3, g0), decibeles(a3, a0), decibeles(g4, g0), decibeles(a4, a0));
			probar("pasabajos saca agudos", decibeles(a1, a0) < -15 && decibeles(g1, g0) > -8);
			probar("pasaaltos saca graves", decibeles(g2, g0) < -10 && decibeles(g2, g0) < decibeles(a2, a0) - 10);
			probar("pasabanda distinto de los otros dos", decibeles(g3, g0) < -3 && decibeles(a3, a0) < decibeles(a2, a0));
			b.editar(Filtro, {2, 100, 0});
			preparar();
		}

		// --- Envolventes ---
		{
			const auto subida = [&](const int _tiempo)
			{
				b.editar(EnvTva + 3, {_tiempo});
				preparar();
				const auto i = tocar(4000);
				const double tope = nivel(b.audio, i + 160000, 8820);
				size_t k = 0;
				while(k < 400 && nivel(b.audio, i + k * 441, 441) < tope / 2)
					++k;
				return k * 10.0;
			};
			const double s0 = subida(0), s1 = subida(50), s2 = subida(80);
			snprintf(t, sizeof(t), "ataque de la TVA en 0, 50 y 80: %.0f, %.0f y %.0f ms hasta la mitad", s0, s1, s2);
			probar(t, s0 < 30 && s1 > s0 && s2 > 2 * s1);
			const auto cola = [&](const int _tiempo)
			{
				b.editar(EnvTva + 3, {0});
				b.editar(EnvTva + 9, {_tiempo});
				preparar();
				const auto i = tocar(500, 4000);
				const double tope = nivel(b.audio, i + 17640, 4410);
				size_t k = 0;
				while(k < 390 && nivel(b.audio, i + 22050 + k * 441, 441) > tope / 10)
					++k;
				return k * 10.0;
			};
			const double c0 = cola(10), c1 = cola(50), c2 = cola(70);
			snprintf(t, sizeof(t), "release en 10, 50 y 70: %.0f, %.0f y %.0f ms hasta la décima parte", c0, c1, c2);
			probar(t, c0 < 100 && c1 > c0 && c2 > c1);
			b.editar(EnvTva + 9, {10});

			b.editar(Filtro, {2, 30, 0, 10, 50, 0, 50, 100});		// cerrado, y la envolvente lo abre
			b.editar(EnvFiltro, {50, 10, 10, 70, 100, 0, 100, 0, 100, 0, 0});
			preparar();
			const auto i = tocar(4000);
			const double antes = armonico(b.audio, i + 2205, 4410, do4 * 10), despues = armonico(b.audio, i + 150000, 4410, do4 * 10);
			snprintf(t, sizeof(t), "la envolvente abre el filtro: el armónico 10 sube %.0f dB", decibeles(despues, antes));
			probar(t, decibeles(despues, antes) > 15);
			neutro(b);

			b.editar(123, {50, 10, 10, 100, 50, 50, 0, 0, 50});		// la altura arranca una octava arriba y baja
			preparar();
			const double v = vaiven(1500);
			snprintf(t, sizeof(t), "la envolvente de altura recorre %.0f cents", v);
			probar(t, v > 300);
			neutro(b);
		}

		// --- LFOs y controles ---
		{
			preparar();
			const double quieto = vaiven(600);
			b.editar(Lfo1, {70});
			b.editar(LfoPitch, {70});
			preparar();
			const double lfo1 = vaiven(1000);
			b.editar(LfoPitch, {50, 70});
			b.editar(Lfo1 + 6, {70});
			preparar();
			const double lfo2 = vaiven(1000);
			snprintf(t, sizeof(t), "vibrato en cents: sin LFO %.0f, LFO 1 %.0f, LFO 2 %.0f", quieto, lfo1, lfo2);
			probar(t, quieto < 2 && lfo1 > 20 && lfo2 > 20);

			b.editar(LfoPitch, {50, 50, 90});						// palanca de modulación al LFO 1
			preparar();
			const double sinPalanca = vaiven(800);
			const double conPalanca = vaiven(800, [&] { b.midi({0xB0, 1, 127}); });
			b.midi({0xB0, 1, 0});
			snprintf(t, sizeof(t), "modulación: %.0f cents en reposo, %.0f a fondo", sinPalanca, conPalanca);
			probar(t, sinPalanca < 2 && conPalanca > 20);
			b.editar(LfoPitch, {50, 50, 50, 90});					// aftertouch al LFO 1
			preparar();
			const double sinAfter = vaiven(800);
			const double conAfter = vaiven(800, [&] { b.midi({0xD0, 127}); });
			b.midi({0xD0, 0});
			snprintf(t, sizeof(t), "aftertouch: %.0f cents en reposo, %.0f a fondo", sinAfter, conAfter);
			probar(t, sinAfter < 2 && conAfter > 20);
			neutro(b);

			const auto ondulacion = [&]
			{
				preparar();
				const auto i = tocar(1500);
				double bajo = 1e9, alto = 0;
				for(int k = 20; k < 140; ++k)
				{
					const double n = nivel(b.audio, i + size_t(k) * 441, 882);
					bajo = std::min(bajo, n);
					alto = std::max(alto, n);
				}
				return decibeles(alto, bajo);
			};
			const double plano = ondulacion();
			b.editar(Lfo1, {70});
			b.editar(Tva + 5, {0, 90});
			const double tremolo = ondulacion();
			b.editar(Tva + 5, {0, 50});
			b.editar(Filtro, {2, 50, 0, 10, 50, 0, 90, 50});
			const double wah = ondulacion();
			snprintf(t, sizeof(t), "el nivel ondula %.1f dB sin LFO, %.1f con LFO en la TVA, %.1f con LFO en el filtro", plano, tremolo, wah);
			probar(t, plano < 1 && tremolo > 3 && wah > plano + 1);
			neutro(b);
		}

		// --- Efectos ---
		{
			b.editar(50, {0, 0});
			b.editar(59, {50});
			const auto seco = [&] { b.editar(52, {0, 0, 0, 0, 0, 0, 0}); };
			struct Efecto { const char* nombre; int llave; int dir; std::vector<int> datos; };
			const Efecto efectos[] = {
				{"distorsión", 52, 60, {0, 80, 80}},
				{"phaser", 53, 63, {50, 60, 90, 80, 100}},
				{"espectro", 54, 68, {0, 30, 0, 30, 0, 30, 2}},
				{"enhancer", 55, 75, {100, 100}},
				{"chorus", 56, 84, {40, 90, 20, 50, 100}},
				{"delay", 57, 77, {100, 100, 100, 0, 100, 0, 10}},
				{"reverb", 58, 89, {5, 0, 50, 10, 60, 100}}};
			// El espectro en 30 armónicos y lo que queda después de soltar
			const auto retrato = [&]
			{
				preparar();
				b.correr(1500);
				const auto i = tocar(600, 1500);
				std::vector<double> r;
				for(int h = 1; h <= 30; ++h)
					r.push_back(armonico(b.audio, i + 8820, 16384, do4 * h));
				r.push_back(nivel(b.audio, i + 26460 + 6615, 22050));
				double resta = 0;	// diferencia entre los dos lados, con la nota sonando
				for(size_t k = i + 8820; k < i + 26460; ++k)
					resta += std::pow(double(b.audio[2 * k]) - b.audio[2 * k + 1], 2);
				r.push_back(std::sqrt(resta / 17640));
				return r;
			};
			seco();
			const auto r0 = retrato(), r1 = retrato();
			const auto distancia = [](const std::vector<double>& _a, const std::vector<double>& _b)
			{
				double s = 0;
				for(size_t k = 0; k < 30; ++k)
					s += std::abs(decibeles(_a[k], _b[k]));
				return s / 30;
			};
			const double azar = distancia(r0, r1);
			printf("       sin efectos, dos veces: %.2f dB de diferencia media, cola %.5f\n", azar, r0[30]);
			for(const auto& e : efectos)
			{
				seco();
				b.editar(e.dir, e.datos);
				b.editar(e.llave, {1});
				const auto r = retrato();
				// Delay y reverb siguen al soltar. El chorus abre el estéreo. Los demás cambian el timbre.
				snprintf(t, sizeof(t), "%s: timbre %.1f dB, cola %.5f, estéreo %.5f", e.nombre, distancia(r, r0), r[30], r[31]);
				probar(t, e.llave >= 57 ? r[30] > 20 * r0[30] && r[30] > 0.0005 : e.llave == 56 ? r[31] > 0.01 && r0[31] < 0.0001 : distancia(r, r0) > azar + 1);
			}
			seco();
			const auto rf = retrato();
			snprintf(t, sizeof(t), "al apagarlos vuelve al sonido original: %.2f dB", distancia(rf, r0));
			probar(t, distancia(rf, r0) < azar + 0.5);
		}
		// --- Área de sistema: filtro de MIX OUT y llaves maestras de efectos ---
		{
			const auto sistema = [&](const int _cual, const int _valor)
			{
				b.midi({0xF0, 0x41, 0x10, 0x3D, 0x12, 2, 0, _cual, _valor, (128 - (2 + _cual + _valor) % 128) % 128, 0xF7});
				b.correr(300);
			};
			b.editar(59, {0});
			for(const int d : {52, 53, 54, 55, 56, 57, 58})
				b.editar(d, {0});
			const std::array<int, 6> armonicos{1, 2, 4, 8, 16, 32};	// Do4 = 262 Hz, de ahí a 8,4 kHz
			const auto medirBandas = [&]
			{
				preparar();
				const auto i = tocar(600);
				std::array<double, 6> r{};
				for(size_t k = 0; k < r.size(); ++k)
					r[k] = armonico(b.audio, i + 8820, 16384, do4 * armonicos[k]);
				return r;
			};
			const auto plano = medirBandas();
			struct Banda { const char* nombre; int cual; size_t centro; };
			for(const auto& [nombre, cual, centro] : {Banda{"Treble", 1, 5}, {"Mid", 2, 2}, {"Bass", 3, 0}})
				for(const int valor : {10, 0})
				{
					sistema(cual, valor);
					const auto r = medirBandas();
					sistema(cual, 5);
					printf("       %s %+d:", nombre, valor - 5);
					for(size_t k = 0; k < r.size(); ++k)
						printf("  %.0f Hz %+.1f dB", do4 * armonicos[k], decibeles(r[k], plano[k]));
					const double d = decibeles(r[centro], plano[centro]);
					printf("\n");
					probar(std::string("el filtro de MIX OUT llega: ") + nombre, valor == 10 ? d > 2 : d < -2);
				}
			const auto vuelta = medirBandas();
			probar("y en 0 vuelve a ser plano", std::abs(decibeles(vuelta[0], plano[0])) < 0.2 && std::abs(decibeles(vuelta[5], plano[5])) < 0.2);

			b.editar(89, {5, 0, 50, 10, 60, 100});
			b.editar(58, {1});
			b.editar(59, {50});
			const auto cola = [&] { preparar(); b.correr(1500); const auto i = tocar(600, 1500); return nivel(b.audio, i + 26460 + 6615, 22050); };
			const double con = cola();
			sistema(6, 0);
			const double sin = cola();
			sistema(6, 1);
			const double otra = cola();
			snprintf(t, sizeof(t), "llave maestra de reverb: cola %.5f, apagada %.5f, prendida %.5f", con, sin, otra);
			probar(t, con > 0.0005 && sin < con / 20 && otra > con / 2);
			neutro(b);
		}

		// --- El programa de efectos dañado se recarga solo (ver Puente::atenderEfectos) ---
		{
			preparar();
			const auto medirLados = [&]
			{
				b.correr(1500);
				const auto i = tocar(800);
				double izq = 0, der = 0;
				for(size_t k = i + 8820; k < i + 30870; ++k)
				{
					izq += std::pow(double(b.audio[2 * k]), 2);
					der += std::pow(double(b.audio[2 * k + 1]), 2);
				}
				return std::pair{std::sqrt(izq / 22050), std::sqrt(der / 22050)};
			};
			const auto [izq0, der0] = medirLados();
			const auto antes = puente.recargas();
			auto& chip = puente.jade().csp(0);
			b.midi({0x90, 60, 100});	// con una tecla apretada espera
			b.correr(100);
			constexpr std::pair<int, int> danio[] = {{0xD8, 0x001004}, {0xDD, 0x001005}, {0xDE, 0}, {0xDF, 0}};	// el que se vio
			for(const auto& [donde, que] : danio)
				for(int k = 0; k < 4; ++k)
					chip.hostWrite(size_t(0x1000 + 4 * donde + k), uint8_t(que >> (8 * (3 - k))));
			chip.cacheProgram();
			b.correr(1000);
			probar("efectos dañados: con una tecla apretada no corta", puente.recargas() == antes);
			b.midi({0x80, 60, 0});
			unsigned ms = 0;
			for(; ms < 4000 && puente.recargas() == antes; ms += 10)
				b.correr(10);
			b.midi({0x90, 64, 100});	// una nota en plena vuelta no se pierde
			const auto desde = b.ahora();
			b.correr(1000);
			const double enseguida = nivel(b.audio, desde, b.ahora() - desde);
			b.midi({0x80, 64, 0});
			b.esperar();
			const auto [izq1, der1] = medirLados();
			snprintf(t, sizeof(t), "al soltarla se recargan en %u ms, y la nota siguiente suena", ms);
			probar(t, puente.recargas() == antes + 1 && enseguida > 0.001);
			snprintf(t, sizeof(t), "el sonido vuelve a ser el de antes: izquierda %+.2f dB, derecha %+.2f dB", decibeles(izq1, izq0), decibeles(der1, der0));
			probar(t, std::abs(decibeles(izq1, izq0)) < 0.1 && std::abs(decibeles(der1, der0)) < 0.1);
		}
		probar("sin errores del núcleo", !placa.nucleo().error());
	}
	catch(const std::exception& e)
	{
		printf("ERROR: %s\n", e.what());
		return 1;
	}
	return g_fallas ? 1 : 0;
}
