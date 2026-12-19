// Modo Multi: cinco partes con un patch cada una y la Special Part, con un sonido por tecla.
// Uso: prueba_multi <firmware 800> <carpeta ROMs 990>
// Licencia: GPL v3.
#include "banco.h"

#include "jadeLib/firmwareHacks.h"

#include <functional>
#include <set>

static double decibeles(const double _a, const double _b) { return 20 * std::log10(std::max(_a, 1e-9) / std::max(_b, 1e-9)); }

// Nivel de un solo canal de audio: 0 izquierda, 1 derecha
static double lado(const std::vector<float>& _a, const size_t _desde, const size_t _n, const unsigned _cual)
{
	double s = 0;
	for(size_t i = _desde; i < _desde + _n; ++i)
		s += double(_a[2 * i + _cual]) * _a[2 * i + _cual];
	return std::sqrt(s / double(_n));
}

// Todos los pares loop/fin que puede usar una onda
static std::set<std::pair<uint32_t, uint32_t>> muestrasDe(const Bytes& _rom, const int _onda)
{
	std::set<std::pair<uint32_t, uint32_t>> r;
	for(int n = 0; n < 128; ++n)
	{
		const auto m = muestraPara(_rom, _onda, n);
		r.insert({m.loop, m.fin});
	}
	return r;
}

struct Pruebas : Banco
{
	const Bytes& ondas;

	void escribir(const std::vector<int>& _dir, const std::vector<int>& _datos)
	{
		int suma = 0;
		midi({0xF0, 0x41, 0x10, 0x3D, 0x12});
		for(const auto& v : {_dir, _datos})
			for(const auto x : v) { midi({x}); suma += x; }
		midi({(128 - suma % 128) % 128, 0xF7});
		correr(40);
	}
	// Con las direcciones del patch entero: en Multi el SysEx saltea el bloque de efectos
	void editarParte(const int _parte, const int _campo, const std::vector<int>& _datos)
	{
		const int d = 0x10 * 128 + (_parte - 1) * 338 + (_campo < 96 ? _campo : _campo - 46);
		escribir({0, d >> 7, d & 127}, _datos);
	}
	void ajustes(const int _parte, const std::vector<int>& _datos, const int _desde = 0) { escribir({3, 0, (_parte - 1) * 6 + _desde}, _datos); }
	void boton(const uint8_t _n)
	{
		placa.boton(_n, true);
		correr(60);
		placa.boton(_n, false);
		correr(200);
	}
	unsigned esperarTodo(const unsigned _tope = 12000)
	{
		unsigned ms = 0;
		for(; ms < _tope && !puente.sincronizado(); ++ms)
			correr(1);
		return ms;
	}
	void elegir(const unsigned _parte)
	{
		for(int i = 0; i < 12 && placa.parte() != _parte; ++i)
			boton(placa.parte() < _parte ? 0x04 : 0x14);
	}
	size_t tocar(const int _canal, const int _nota, const unsigned _ms, const unsigned _despues)
	{
		const auto i = ahora();
		midi({0x90 | _canal, _nota, 100});
		correr(_ms);
		midi({0x80 | _canal, _nota, 64});
		correr(_despues);
		return i;
	}
	// Muestras del EP que arrancan con una nota
	std::set<std::pair<uint32_t, uint32_t>> arrancan(const std::function<void()>& _tocar)
	{
		const auto antes = voces(puente);
		_tocar();
		correr(60);
		const auto ya = voces(puente);
		std::set<std::pair<uint32_t, uint32_t>> r;
		for(size_t v = 0; v < ya.size(); ++v)
			// Otra muestra, o la misma desde el principio. La altura no dice nada: en la percusión se mueve sola.
			if(antes[v].loop != ya[v].loop || antes[v].fin != ya[v].fin || (ya[v].posicion < antes[v].posicion && ya[v].posicion < ya[v].loop))
				r.insert({ya[v].loop, ya[v].fin});
		return r;
	}
	bool usaOndas(const std::set<std::pair<uint32_t, uint32_t>>& _suenan, const std::vector<int>& _ondas) const
	{
		bool bien = !_suenan.empty();
		std::set<std::pair<uint32_t, uint32_t>> todas;
		for(const auto o : _ondas)
			todas.merge(muestrasDe(ondas, o));
		for(const auto& s : _suenan)
			bien &= todas.contains(s);
		return bien;
	}
	std::vector<int> ondasDelPatch(const Bytes& _p) const
	{
		std::vector<int> r;
		for(unsigned t = 0; t < 4; ++t)
			if(_p[33] >> t & 1)
				r.push_back(_p[96 + t * 72 + 15] * 128 + _p[96 + t * 72 + 16]);
		return r;
	}
	int ondaDeTecla(const int _nota) const
	{
		const auto k = placa.kit();
		const auto d = Placa::InicioTeclas + size_t(_nota - 36) * Placa::TamTecla + Placa::InicioToneTecla;
		return k[d + 15] * 128 + k[d + 16];
	}
	void callar() { correr(2500); }
};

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
		Pruebas b{{placa, puente, {}}, roms.ondas};
		arrancar(b);
		b.esperar();
		char t[240];

		probar("arranca en Single", !placa.multi() && placa.parte() == 0);
		const auto programa = [&]	// los dos chips de efectos, sin lo que el firmware retoca todo el tiempo
		{
			std::vector<uint8_t> r;
			for(int c = 0; c < 2; ++c)
			{
				const auto& chip = puente.jade().csp(c).base();
				for(unsigned i = 0; i < 0x300; ++i)
					r.insert(r.end(), {chip.instr0[i], chip.instr1[i], chip.instr2[i]});
			}
			return r;
		};
		b.correr(500);
		const auto single = b.arrancan([&] { b.midi({0x90, 60, 100}); });
		b.midi({0x80, 60, 64});
		b.callar();

		// --- Entrar ---
		placa.boton(Placa::BotonMulti, true);
		unsigned ms = 0, primera = 0;
		for(; ms < 15000 && !(placa.multi() && puente.sincronizado()); ++ms)
		{
			if(ms == 60)
				placa.boton(Placa::BotonMulti, false);
			if(ms == 100)
				b.midi({0x90, 60, 100});	// una nota mientras todavía carga
			const auto i = b.ahora();
			b.correr(1);
			if(!primera && ms > 800 && nivel(b.audio, i, 44) > 0.003)
				primera = ms;
		}
		b.midi({0x80, 60, 64});
		sprintf_s(t, "entra en Multi: la parte elegida suena a los %u ms y está todo a los %u", primera, ms);
		probar(t, placa.multi() && primera && primera < 2500 && ms < 8000);
		printf("       [%s] [%s]\n", placa.pantalla(0, 0).c_str(), placa.pantalla(0, 1).c_str());
		b.callar();

		// --- Cada parte con su patch, por su canal ---
		for(int p = 1; p <= 5; ++p)
		{
			const auto patch = placa.patchEdicion(unsigned(p));
			const auto i = b.ahora();
			const auto s = b.arrancan([&] { b.midi({0x90 | (p - 1), 60, 100}); });
			b.correr(400);
			const double n = nivel(b.audio, i, 18000);
			b.midi({0x80 | (p - 1), 60, 64});
			sprintf_s(t, "canal %d: suena la parte %d, %.16s (nivel %.3f)", p, p, reinterpret_cast<const char*>(patch.data()), n);
			probar(t, n > 0.002 && b.usaOndas(s, b.ondasDelPatch(patch)));
			b.callar();
		}
		for(const int canal : {5, 6, 10, 15})
			probar("canal " + std::to_string(canal + 1) + ": no responde ninguna parte", b.arrancan([&] { b.midi({0x90 | canal, 60, 100}); }).empty());

		// --- Special Part: cada tecla con su onda ---
		unsigned bien = 0;
		for(int n = 36; n <= 96; ++n)
		{
			const auto s = b.arrancan([&] { b.midi({0x99, n, 100}); });
			const bool ok = b.usaOndas(s, {b.ondaDeTecla(n)});
			if(!ok)
				printf("       tecla %d, onda %d: arrancan %zu voces\n", n, b.ondaDeTecla(n), s.size());
			bien += ok;
			b.midi({0x89, n, 64});
			b.correr(150);
		}
		sprintf_s(t, "Special Part: %u de 61 teclas usan su onda", bien);
		probar(t, bien == 61);
		b.callar();

		// --- El teclado propio toca la parte elegida ---
		for(const unsigned p : {3u, 6u, 2u})
		{
			b.elegir(p);
			const auto s = b.arrancan([&] { placa.tecla(60, 100, true); });
			placa.tecla(60, 64, false);
			probar("el teclado toca la parte elegida: " + placa.pantalla(0, 0), placa.parte() == p &&
				b.usaOndas(s, p == 6 ? std::vector{b.ondaDeTecla(60)} : b.ondasDelPatch(placa.patchEdicion(p))));
			b.callar();
		}
		// Cambiar de parte con la nota apretada: la de antes se tiene que soltar
		placa.tecla(60, 100, true);
		b.correr(300);
		b.elegir(1);
		placa.tecla(60, 64, false);
		b.correr(5000);
		sprintf_s(t, "cambiar de parte con una tecla apretada no la deja colgada (queda %.6f)", nivel(b.audio, b.ahora() - 4410, 4410));
		probar(t, nivel(b.audio, b.ahora() - 4410, 4410) < 0.0005);
		// Canal en OFF
		b.ajustes(1, {16}, 2);
		probar("con el canal en OFF no suena por MIDI", b.arrancan([&] { b.midi({0x90, 60, 100}); }).empty());
		probar("y con el teclado sí", !b.arrancan([&] { placa.tecla(60, 100, true); }).empty());
		placa.tecla(60, 64, false);
		b.ajustes(1, {0}, 2);
		b.callar();

		// --- Nivel, pan y efectos, con un sonido parejo en las partes 1 y 2 ---
		for(const int p : {1, 2})
		{
			b.editarParte(p, 16, {100, 0, 127});
			b.editarParte(p, 25, {12, 12, 12, 0, 0, 0});
			b.editarParte(p, 33, {1, 1});
			for(const int d : {36, 39, 41})
				b.editarParte(p, d, {15});
			b.editarParte(p, 96, {0, 1});
			b.editarParte(p, 98, {0, 0, 0, 0, 50, 0, 0, 0, 0, 0, 50, 0});
			b.editarParte(p, 110, {0, 0, 0, 48, 50, 0, 12, 1, 0, 50, 50, 0, 0});
			b.editarParte(p, 123, {50, 10, 10, 50, 0, 50, 0, 0, 50});
			b.editarParte(p, 132, {2, 100, 0, 10, 50, 0, 50, 50});
			b.editarParte(p, 140, {50, 10, 10, 0, 100, 0, 100, 0, 100, 0, 0});
			b.editarParte(p, 151, {1, 60, 10, 100, 50, 0, 50});
			b.editarParte(p, 158, {50, 10, 10, 0, 100, 0, 100, 0, 100, 10});
			b.ajustes(p, {100, 30, p - 1, 0, 0, 0});
		}
		probar("las ediciones llegan al 990", b.esperarTodo() < 6000);
		b.callar();
		struct Medida { double izq, der, cola, agudo; };
		const auto medir = [&](const int _parte)
		{
			b.esperarTodo();
			b.correr(1200);
			const auto i = b.tocar(_parte - 1, 60, 1000, 1200);
			double grave = 0;	// diferencia entre muestras vecinas: sube con los agudos
			for(size_t k = i + 13230; k < i + 35280; ++k)
				grave += std::pow(b.audio[2 * k + 2] - b.audio[2 * k], 2);
			return Medida{lado(b.audio, i + 13230, 22050, 0), lado(b.audio, i + 13230, 22050, 1), nivel(b.audio, i + 44100 + 13230, 13230), std::sqrt(grave / 22050)};
		};
		const auto base1 = medir(1), base2 = medir(2);
		const auto iguales = [](const Medida& _a, const Medida& _b) { return std::abs(decibeles(_a.izq, _b.izq)) < 0.5 && std::abs(decibeles(_a.der, _b.der)) < 0.5; };
		sprintf_s(t, "dos partes iguales suenan igual (%.2f dB de diferencia)", decibeles(base1.izq, base2.izq));
		probar(t, base1.izq > 0.005 && iguales(base1, base2));

		double antes = 1e9;
		for(const int n : {100, 80, 50, 20, 0})
		{
			b.ajustes(1, {n});
			const auto m = medir(1);
			sprintf_s(t, "nivel de la parte 1 en %d: %.1f dB", n, decibeles(m.izq, base1.izq));
			probar(t, m.izq < antes && (n || m.izq < 0.0005));
			antes = m.izq;
		}
		probar("y la parte 2 sigue igual", iguales(medir(2), base2));
		b.ajustes(1, {100});
		double balance = 1e9;
		for(const int n : {0, 15, 30, 45, 60})
		{
			b.ajustes(1, {n}, 1);
			const auto m = medir(1);
			const double d = decibeles(m.izq, m.der);
			sprintf_s(t, "pan de la parte 1 en %d: izquierda menos derecha, %.1f dB", n - 30, d);
			probar(t, d < balance && (n != 30 || std::abs(d) < 0.5) && (n != 0 || d > 20) && (n != 60 || d < -20));
			balance = d;
		}
		b.ajustes(1, {30}, 1);

		// Efectos de Multi: delay de un solo toque, chorus y reverb
		b.escribir({2, 0, 7}, {110, 0, 110, 100, 110, 100, 49});
		b.escribir({2, 0, 0x0E}, {30, 60, 20, 49, 100});
		b.escribir({2, 0, 0x13}, {4, 0, 50, 16, 40, 100});
		const auto seco = medir(1);
		for(const int modo : {1, 2, 3})
		{
			b.ajustes(1, {modo, 100}, 4);
			const auto m = medir(1);
			sprintf_s(t, "efectos de la parte 1, modo %d: la cola es %.1f dB contra %.1f sin efectos", modo, decibeles(m.cola, m.izq), decibeles(seco.cola, seco.izq));
			probar(t, m.cola > seco.cola * 5 && m.cola > 0.0005);
		}
		b.correr(6000);	// que se apague la cola de la parte 1
		const auto otra = medir(2);
		sprintf_s(t, "la parte 2, en DRY, sigue sin efectos (cola %.6f)", otra.cola);
		probar(t, otra.cola < seco.cola * 2 + 1e-4);
		b.ajustes(1, {3, 1}, 3);	// DIR y efectos puestos
		probar("la salida directa va sin efectos", medir(1).cola < seco.cola * 2 + 1e-4);
		b.ajustes(1, {0, 0, 0}, 3);

		// Ecualizador del patch. El firmware del 990 sólo lo aplica en la parte 1: docs/multi.md
		for(const int p : {1, 2})
		{
			b.editarParte(p, 41, {0});
			const auto ecu1 = medir(1), ecu2 = medir(2);
			const double baja1 = decibeles(base1.agudo, ecu1.agudo), baja2 = decibeles(base2.agudo, ecu2.agudo);
			sprintf_s(t, "ecualizador de la parte %d: los agudos bajan %.1f dB en la 1 y %.1f en la 2%s", p, baja1, baja2, p == 2 ? " (límite conocido)" : "");
			probar(t, (p == 1 ? baja1 > 1 : std::abs(baja1) < 0.3) && std::abs(baja2) < 0.3);
			b.editarParte(p, 41, {15});
		}

		// Controles por parte
		const auto altura = [&](const int _canal)
		{
			b.callar();
			const auto i = b.ahora();
			b.midi({0x90 | _canal, 60, 100});
			b.correr(600);
			const double hz = ::medir(b.audio, i + 8820, 8820, 261.63 * 1.06);
			b.midi({0x80 | _canal, 60, 64});
			return hz;
		};
		const double sin = altura(0);
		b.editarParte(1, 25, {12, 1, 12});
		b.midi({0xE0, 127, 127});
		b.correr(50);
		const double con = altura(0), ajena = altura(1);
		sprintf_s(t, "el bender de la parte 1 sube %.0f cents y en la 2 cambia %.0f", 1200 * std::log2(con / sin), 1200 * std::log2(ajena / sin));
		probar(t, std::abs(1200 * std::log2(con / sin) - 100) < 10 && std::abs(1200 * std::log2(ajena / sin)) < 5);
		b.midi({0xE0, 0, 64});

		// --- Cambio de patch de una parte, con nota pegada ---
		b.callar();
		const auto nuevo = b.arrancan([&] { b.midi({0xC2, 12}); b.midi({0x92, 60, 100}); b.correr(700); });
		probar("Program Change y nota seguidos: la nota usa el patch nuevo", b.usaOndas(nuevo, b.ondasDelPatch(placa.patchEdicion(3))));
		b.midi({0x82, 60, 64});

		// --- El programa de efectos no se rompe ---
		const auto agitar = [&](const unsigned _vueltas)
		{
			unsigned azar = 12345;
			const auto tirar = [&](const unsigned _n) { azar = azar * 1103515245 + 12345; return int(azar >> 16) % int(_n); };
			for(unsigned i = 0; i < _vueltas; ++i)
			{
				const int canal = tirar(5);
				b.midi({0xC0 | canal, tirar(64)});
				b.midi({0x90 | canal, 48 + tirar(24), 100});
				b.escribir({2, 0, 0x13}, {tirar(8)});
				b.ajustes(1 + tirar(5), {tirar(4)}, 4);
				b.correr(unsigned(tirar(300)));
				b.audio.clear();
			}
			for(int c = 0; c < 5; ++c)
				b.midi({0xB0 | c, 123, 0});
		};
		const auto fijar = [&]
		{
			for(int p = 1; p <= 5; ++p)
			{
				b.midi({0xC0 | (p - 1), p});
				b.ajustes(p, {1, 50}, 4);
			}
			// El programa guarda por dónde pasa cada voz y algo del tipo de reverb anterior:
			// se deja todo en el mismo punto, o se vería como una diferencia
			for(const int tipo : {0, 4})
			{
				b.escribir({2, 0, 0x13}, {tipo});
				b.correr(300);
			}
			b.esperarTodo();
			for(int n = 0; n < 24; ++n)
				b.midi({0x90, 40 + n, 100});
			b.correr(600);
			b.midi({0xB0, 123, 0});
			b.correr(1500);
		};
		fijar();
		const auto sano = programa();
		b.correr(3000);
		std::set<size_t> solos;		// los que el firmware mueve sin que nadie toque nada
		for(int k = 0; k < 40; ++k)
		{
			b.correr(50);
			const auto ahora = programa();
			for(size_t i = 0; i < sano.size(); ++i)
				if(ahora[i] != sano[i])
					solos.insert(i);
		}
		printf("       se mueven solos %zu bytes\n", solos.size());
		agitar(150);
		fijar();
		const auto despues = programa();
		size_t distintas = 0;
		// Los medios del ecualizador en 0 dB quedan escritos de más de una forma según el valor anterior.
		// Lo hace el firmware del 990 solo, sin el puente: no cuenta.
		for(size_t i = 0x900 + 0x04F * 3; i < 0x900 + 0x056 * 3; ++i)
			solos.insert(i);
		for(size_t i = 0; i < sano.size(); ++i)
			if(sano[i] != despues[i] && !solos.contains(i))
			{
				if(++distintas <= 60)
					printf("       chip %zu instr %03zX byte %zu: %02X > %02X\n", i / 0x900, i % 0x900 / 3, i % 3, sano[i], despues[i]);
			}
		sprintf_s(t, "después de 150 cambios al azar, el programa de efectos vuelve igual (%zu bytes distintos)", distintas);
		probar(t, distintas == 0);
		probar("y el 990 sigue copiando al 800", puente.sincronizado());

		// --- Ida y vuelta ---
		for(int i = 0; i < 7; ++i)		// termina en Single
			b.boton(i % 2 ? Placa::BotonMulti : uint8_t(0x2D));
		probar("entrar y salir rápido termina en Single", !placa.multi() && b.esperarTodo() < 6000);
		b.callar();
		const auto vuelta = b.arrancan([&] { b.midi({0x90, 60, 100}); });
		b.midi({0x80, 60, 64});
		probar("Single usa las mismas muestras que antes", vuelta == single);
		sprintf_s(t, "sin recargas de efectos (%u) ni errores del firmware %s", puente.recargas(), placa.nucleo().textoError().c_str());
		probar(t, puente.recargas() == 0 && !placa.nucleo().error());
	}
	catch(const std::exception& e)
	{
		printf("Error: %s\n", e.what());
		return 1;
	}
	printf("%s\n", g_fallas ? "HAY FALLAS" : "Todo bien");
	return g_fallas != 0;
}
