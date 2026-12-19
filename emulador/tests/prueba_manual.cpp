// Lo que suena contra los números que publica el manual del JD-800 (páginas V-60 y siguientes):
// tiempos de delay y reverb, velocidad del chorus y ecualizador del patch.
// Uso: prueba_manual <firmware 800> <carpeta ROMs 990>
// Licencia: GPL v3.
#include "banco.h"

// Amplitud de una frecuencia, con ventana
static double tono(const std::vector<float>& _a, const size_t _desde, const size_t _n, const double _hz)
{
	double re = 0, im = 0;
	for(size_t i = 0; i < _n; ++i)
	{
		const double v = _a[2 * (_desde + i)] * (1 - std::cos(6.283185307 * double(i) / double(_n)));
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
		Puente puente(placa, Roms990::leer(_argv[2]));
		Banco b{placa, puente, {}};
		arrancar(b);
		neutro(b);
		char t[200];
		const auto tocar = [&](const int _nota, const unsigned _ms, const unsigned _despues)
		{
			b.esperar();
			b.correr(1500);
			const auto i = b.ahora();
			b.midi({0x90, _nota, 100});
			b.correr(_ms);
			b.midi({0x80, _nota, 64});
			b.correr(_despues);
			return i;
		};
		b.editar(50, {0, 0});
		b.editar(59, {50});

		// --- Delay: un golpe de ruido y su eco ---
		b.editar(111, {0, 97});
		b.editar(77, {0, 0, 0, 0, 0, 0, 49});
		b.editar(57, {1});
		for(const auto& [valor, ms] : {std::pair{59, 10.0}, {89, 40.0}, {95, 100.0}, {105, 200.0}, {125, 600.0}})
		{
			b.editar(77, {valor, 100});
			const auto i = tocar(60, 5, 900);
			// El eco es una copia: el desplazamiento donde la señal más se parece a sí misma
			const auto esperado = size_t(ms * 44.1);
			double mejor = 0;
			size_t cual = 0;
			for(size_t d = esperado * 7 / 10; d <= esperado * 13 / 10; ++d)
			{
				double s = 0;
				for(size_t k = i; k < i + 8000; ++k)
					s += double(b.audio[2 * k]) * b.audio[2 * (k + d)];
				if(std::abs(s) > mejor)
				{
					mejor = std::abs(s);
					cual = d;
				}
			}
			snprintf(t, sizeof(t), "delay en %d: el manual dice %.0f ms, medido %.2f", valor, ms, double(cual) / 44.1);
			probar(t, std::abs(double(cual) / 44.1 - ms) < 0.02 * ms + 0.5);
		}
		b.editar(57, {0});

		// --- Reverb: velocidad de la caída ---
		// Curva de Schroeder: en cada momento, la energía que todavía falta llegar. Baja sin pozos.
		// Se mide entre -5 y -35 dB y se lleva a 60 dB (T30). Contar directo hasta -60 no sirve acá:
		// con una nota el piso de ruido queda justo ahí, y con un acorde el arranque incluye el sonido
		// directo. Ver docs/comparacion.md.
		b.editar(58, {1});
		std::vector<double> cocientes;
		for(const auto& [valor, s] : {std::pair{9, 1.0}, {19, 2.0}, {39, 4.0}, {69, 7.0}})
		{
			b.editar(89, {2, 0, 0, 16, valor, 100});	// HALL1, sin recorte de agudos
			b.esperar();
			b.correr(1500);
			constexpr int Acorde[] = {48, 55, 60, 64, 67, 72};
			for(const int n : Acorde)
				b.midi({0x90, n, 127});
			b.correr(200);
			const auto suelta = b.ahora();
			for(const int n : Acorde)
				b.midi({0x80, n, 64});
			b.correr(unsigned(s * 1500) + 1500);
			std::vector<double> e;		// energía cada 10 ms
			for(size_t k = suelta; k + 441 <= b.audio.size() / 2; k += 441)
				e.push_back(std::pow(nivel(b.audio, k, 441), 2));
			double piso = 0;
			for(size_t k = e.size() - 50; k < e.size(); ++k)
				piso += e[k] / 50;
			size_t fin = 0;
			while(fin < e.size() && e[fin] > 2 * piso)
				++fin;
			std::vector<double> falta(fin + 1, 0);
			for(size_t k = fin; k-- > 0;)
				falta[k] = falta[k + 1] + e[k] - piso;
			const auto cruza = [&](const double _db) { size_t k = 0; while(k < fin && 10 * std::log10(falta[k] / falta[0]) > _db) ++k; return double(k) * 0.01; };
			const double t60 = 2 * (cruza(-35) - cruza(-5));
			cocientes.push_back(t60 / s);
			snprintf(t, sizeof(t), "reverb en %d: el manual dice %.1f s, la caída medida da %.2f (%.2f veces), margen sobre el ruido %.0f dB", valor, s, t60, t60 / s, 10 * std::log10(e[0] / piso));
			probar(t, 10 * std::log10(e[0] / piso) > 45);
		}
		const auto [menor, mayor] = std::minmax_element(cocientes.begin(), cocientes.end());
		snprintf(t, sizeof(t), "la reverb sigue la escala del manual con un factor fijo: entre %.2f y %.2f", *menor, *mayor);
		probar(t, *mayor / *menor < 1.05);
		b.editar(58, {0});

		// --- Chorus: cada cuánto se repite el vaivén. Más rápido que 3 Hz este método no lo distingue ---
		b.editar(111, {0, 0});
		b.editar(56, {1});
		for(const auto& [valor, hz] : {std::pair{4, 0.5}, {9, 1.0}, {19, 2.0}, {29, 3.0}})
		{
			b.editar(84, {valor, 60, 20, 49, 100});
			const auto i = tocar(72, 9000, 500);
			std::vector<double> e;		// el armónico 5 sube y baja al sumarse con su copia
			for(size_t k = 0; k < 800; ++k)
				e.push_back(tono(b.audio, i + 22050 + k * 441, 882, 523.25 * 5));
			double media = 0;
			for(const auto x : e)
				media += x / double(e.size());
			std::vector<double> c(450);
			for(size_t d = 0; d < c.size(); ++d)
			{
				for(size_t k = 0; k + d < e.size(); ++k)
					c[d] += (e[k] - media) * (e[k + d] - media);
				c[d] /= double(e.size() - d);
			}
			const double esperado = 100 / hz;
			size_t mejor = size_t(esperado * 0.7);
			for(size_t d = mejor; d < std::min(size_t(esperado * 1.4) + 1, c.size() - 1); ++d)
				if(c[d] > c[mejor])
					mejor = d;
			const double medido = 100.0 / double(mejor);
			snprintf(t, sizeof(t), "chorus en %d: el manual dice %.1f Hz, medido %.2f (repetición %.2f)", valor, hz, medido, c[mejor] / c[0]);
			probar(t, std::abs(medido - hz) < 0.06 * hz && c[mejor] > 0.5 * c[0]);
		}
		b.editar(56, {0});

		// --- Ecualizador del patch: 1 dB por paso, centrado en 15 ---
		// Graves y agudos son de estante: la ganancia entera se alcanza recién lejos de la frecuencia
		// de corte, más allá de lo que se puede medir acá. Se les pide del 75 % para arriba.
		const double do2 = 440 * std::pow(2, -33 / 12.0);	// 65,4 Hz
		const auto armonico = [&](const double _hz) { const auto i = tocar(36, 900, 300); return tono(b.audio, i + 13230, 22050, std::round(_hz / do2) * do2); };
		struct Banda { const char* nombre; bool estante; int dir; std::vector<int> otros; int dirOtros; double hz; };
		for(const auto& [nombre, estante, dir, otros, dirOtros, hz] : {
			Banda{"graves, 400 Hz", true, 36, {1}, 35, 65}, {"medios, 1 kHz, Q 1", false, 39, {7, 1}, 37, 1000}, {"medios, 4 kHz, Q 4", false, 39, {13, 3}, 37, 4000}, {"agudos, 4 kHz", true, 41, {0}, 40, 14000}})
		{
			b.editar(dirOtros, otros);
			const double plano = armonico(hz);
			for(const int db : {12, -12})
			{
				b.editar(dir, {15 + db});
				const double medido = 20 * std::log10(armonico(hz) / plano);
				snprintf(t, sizeof(t), "ecualizador, %s: el manual dice %+d dB, medido %+.1f", nombre, db, medido);
				probar(t, estante ? medido / db > 0.75 && medido / db < 1.05 : std::abs(medido - db) < 0.5);
			}
			b.editar(dir, {15});
		}
		printf(g_fallas ? "\n%d fallas\n" : "\nTodo bien\n", g_fallas);
	}
	catch(const std::exception& _e)
	{
		printf("FALLA  %s\n", _e.what());
		return 1;
	}
	return g_fallas != 0;
}
