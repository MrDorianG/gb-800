// Guardar y recuperar el sinte entero, y que suene a tiempo en bloques como los de un DAW.
// Uso: prueba_estado <carpeta con todas las ROMs>
// Licencia: GPL v3.
#include "banco.h"
#include "motor.h"

#include "synthLib/boardThread.h"

#include <chrono>
#include <set>

using Eventos = std::vector<synthLib::SMidiEvent>;
using Hilo = synthLib::BoardThread<Motor>;

static std::string pantallas(Motor& _m)
{
	std::string s;
	for(unsigned c = 0; c < 2; ++c)
		for(unsigned l = 0; l < 2; ++l)
			s += "[" + _m.placa().pantalla(c, l) + "]";
	return s;
}

static synthLib::SMidiEvent corto(const int _a, const int _b, const int _c = 0)
{
	return {synthLib::MidiEventSource::Host, uint8_t(_a), uint8_t(_b), uint8_t(_c)};
}

static synthLib::SMidiEvent escribir(const std::vector<int>& _direccionYDatos)
{
	synthLib::SMidiEvent e(synthLib::MidiEventSource::Host);
	int suma = 0;
	for(const int b : {0xF0, 0x41, 0x10, 0x3D, 0x12}) e.sysex.push_back(uint8_t(b));
	for(const int b : _direccionYDatos) { e.sysex.push_back(uint8_t(b)); suma += b; }
	e.sysex.push_back(uint8_t((128 - suma % 128) % 128));
	e.sysex.push_back(0xF7);
	return e;
}

static std::vector<float> tocar(Motor& _m, const unsigned _ms)
{
	std::vector<float> a;
	_m.addMidiEvent(corto(0x90, 60, 100));
	for(unsigned i = 0; i < _ms * 441 / 10; ++i)
	{
		const auto [l, r] = _m.renderSample();
		a.push_back(float(l) * Motor::Escala);
		a.push_back(float(r) * Motor::Escala);
	}
	_m.addMidiEvent(corto(0x80, 60, 64));
	return a;
}

static void pulsar(Motor& _m, const uint8_t _boton)
{
	_m.boton(_boton, true);
	_m.correrEnSilencio(60);
	_m.boton(_boton, false);
	_m.correrEnSilencio(500);
}

int main(const int _argc, char** _argv)
{
	if(_argc < 2)
		return 2;
	try
	{
		const auto roms = Roms::buscar(_argv[1]);
		probar("dos instancias comparten las ROMs", Roms::buscar(_argv[1]) == roms);

		Motor a(roms);
		const auto vacio = a.guardar();
		printf("       estado sin tocar nada: %zu bytes\n", vacio.size());
		probar("sin cambios, el estado no lleva datos de los patches", vacio.size() < 64);

		// Cambios de todo tipo: patch elegido, parámetros sin guardar, afinación, y un patch pisado con WRITE
		a.addMidiEvent(corto(0xC0, 20));
		a.correrEnSilencio(600);
		a.addMidiEvent(escribir({0, 0, 0, 'G', 'a', 'r', 'y', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' '}));
		a.correrEnSilencio(300);
		pulsar(a, 0x3C);						// WRITE, a la posición actual
		pulsar(a, Placa::BotonConfirmar);
		a.correrEnSilencio(1500);
		const bool pisado = a.placa().bateria()[Placa::PatchesBateria + 20 * Placa::TamPatchGuardado] == 'G';
		probar("WRITE guarda en la memoria: " + pantallas(a), pisado);
		pulsar(a, Placa::BotonExit);
		a.addMidiEvent(corto(0xC0, 41));
		a.correrEnSilencio(600);
		for(int t = 0; t < 4; ++t)				// cutoff de cada tone, sin guardar
			a.addMidiEvent(escribir({0, (96 + t * 72 + 37) >> 7, (96 + t * 72 + 37) & 127, 20 + t * 10}));
		a.addMidiEvent(escribir({2, 0, 0, 70}));	// Master Tune
		a.addMidiEvent(escribir({2, 0, 1, 8}));		// Treble +3
		a.correrEnSilencio(1000);

		const auto estado = a.guardar();
		printf("       estado con cambios: %zu bytes\n", estado.size());
		const auto t0 = std::chrono::steady_clock::now();
		Motor b(roms, estado);
		printf("       abrir: %.2f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
		probar("vuelve la memoria entera", a.placa().bateria() == b.placa().bateria());
		probar("vuelve el patch en edición, con lo que no se guardó", a.placa().edicion() == b.placa().edicion() && b.placa().parametroTone(3, Placa::ParamCutoff) == 50);
		probar("vuelve la afinación", b.placa().sistema().afinacion == 70);
		probar("vuelve el filtro de MIX OUT", b.placa().sistema().agudos == 8);
		printf("       antes   %s\n       después %s\n", pantallas(a).c_str(), pantallas(b).c_str());
		probar("la pantalla muestra lo mismo", pantallas(a) == pantallas(b));
		probar("el motor de sonido tiene ese patch", b.puente().sincronizado());
		probar("guardar otra vez da lo mismo", b.guardar() == estado);
		Motor b2(roms, estado);
		const auto sonidoB = tocar(b, 1000), sonidoB2 = tocar(b2, 1000);
		probar("abrir dos veces el mismo proyecto suena idéntico", sonidoB == sonidoB2 && nivel(sonidoB, 0, 44100) > 0.001);

		// --- Modo Multi ---
		{
			Motor m(roms, estado);
			const auto parte = [](Motor& _m) { return _m.placa().parte(); };
			const auto suenan = [](Motor& _m, const synthLib::SMidiEvent& _e)	// partes que arrancan una nota
			{
				std::set<unsigned> r;
				_m.correrEnSilencio(20);
				_m.addMidiEvent(_e);
				for(int i = 0; i < 20; ++i)
				{
					_m.placa().correr(1);	// sin el puente, que se lleva los mensajes
					for(const auto& v : _m.placa().mensajesVoces())
						if(v.evento == 0)
							r.insert(v.datos[6]);
				}
				return r;
			};
			using Cuales = std::set<unsigned>;
			pulsar(m, Placa::BotonMulti);
			pulsar(m, 0x04);
			pulsar(m, 0x04);
			m.correrEnSilencio(7000);
			probar("en Multi el motor se sincroniza", parte(m) == 3 && m.puente().sincronizado() && m.estadoPanel().parte == 3);
			const auto sinEditar = m.guardar();
			m.addMidiEvent(escribir({3, 0, 12, 77, 10}));		// nivel y pan de la parte 3
			const int direccion = 0x10 * 128 + 2 * 338 + 50 + 37;
			m.addMidiEvent(escribir({0, direccion >> 7, direccion & 127, 33}));	// cutoff del tone A de la parte 3
			m.addMidiEvent(escribir({1, 0, 10, 'Z'}));			// nombre de la primera tecla del kit
			m.addMidiEvent(escribir({2, 0, 0x18, 91}));			// nivel de la reverb de Multi
			m.correrEnSilencio(1500);
			probar("por defecto toca la parte elegida, venga del canal que venga",
				suenan(m, corto(0x90, 60, 100)) == Cuales{3} && suenan(m, corto(0x99, 62, 100)) == Cuales{3});
			m.addMidiEvent(corto(0x80, 60, 64));
			m.addMidiEvent(corto(0x89, 62, 64));
			pulsar(m, 0x04);
			probar("al cambiar de parte toca la nueva", suenan(m, corto(0x90, 60, 100)) == Cuales{4});
			pulsar(m, 0x14);
			bool solto = false;		// la nota era de la parte 4
			m.addMidiEvent(corto(0x80, 60, 64));
			for(int i = 0; i < 20; ++i)
			{
				m.placa().correr(1);
				for(const auto& v : m.placa().mensajesVoces())
					solto |= v.evento == 1 && v.datos[6] == 4 && v.datos[8] == 60;
			}
			probar("y la nota se suelta en la parte donde se apretó", solto);
			m.addMidiEvent(corto(0xE5, 0, 127));
			m.addMidiEvent(corto(0xB5, 64, 127));
			m.correrEnSilencio(100);
			probar("bender y pedal van a la parte elegida", m.placa().controles(2).bender == 252 && m.placa().controles(2).pedal && !m.placa().controles(1).pedal);
			m.addMidiEvent(corto(0xB5, 64, 0));
			pulsar(m, 0x04);
			m.addMidiEvent(corto(0x90, 64, 100));
			m.correrEnSilencio(100);
			probar("al pasar a otra parte, los de la anterior vuelven al reposo", m.placa().controles(2).bender == 0 && !m.placa().controles(2).pedal);
			m.addMidiEvent(corto(0x80, 64, 64));
			pulsar(m, 0x14);
			m.addMidiEvent(corto(0x90, 30, 100));	// más grave que el teclado del 800
			m.correrEnSilencio(50);
			m.addMidiEvent(corto(0x80, 30, 64));
			m.ponerPorCanales(true);
			probar("por canales, cada uno toca su parte", suenan(m, corto(0x90, 60, 100)) == Cuales{1} &&
				suenan(m, corto(0x94, 60, 100)) == Cuales{5} && suenan(m, corto(0x99, 60, 100)) == Cuales{6} && suenan(m, corto(0x9C, 60, 100)).empty());
			for(const int c : {0, 4, 9})
				m.addMidiEvent(corto(0x80 | c, 60, 64));
			m.correrEnSilencio(1500);

			const auto enMulti = m.guardar();
			printf("       estado en Multi: %zu bytes sin editar y %zu editado\n", sinEditar.size(), enMulti.size());
			const auto t1 = std::chrono::steady_clock::now();
			Motor n(roms, enMulti);
			printf("       abrir: %.2f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count());
			probar("abre en Multi, en la misma parte y por canales", n.placa().parte() == 3 && n.porCanales() && n.puente().sincronizado());
			bool mismos = m.placa().kit() == n.placa().kit() && m.placa().efectosMulti() == n.placa().efectosMulti();
			for(unsigned p = 1; p <= 6; ++p)
				mismos &= m.placa().datosParte(p) == n.placa().datosParte(p) && (p == 6 || m.placa().edicion(p) == n.placa().edicion(p));
			probar("vuelven los 5 patches, los ajustes, los efectos y el kit", mismos && n.placa().kit()[10] == 'Z' &&
				n.placa().datosParte(3).nivel == 77 && n.placa().edicion(3)[panel::InicioTones + 37] == 33);
			probar("la pantalla muestra lo mismo en Multi: " + pantallas(n), pantallas(m) == pantallas(n));
			probar("guardar otra vez en Multi da lo mismo", n.guardar() == enMulti);
			n.ponerPorCanales(false);
			probar("se guarda PARTE o CANALES", n.guardar() != enMulti);
			bool aviso = false;
			try { Motor x(roms, Bytes(enMulti.begin(), enMulti.end() - 3)); } catch(const std::runtime_error&) { aviso = true; }
			probar("un estado de Multi cortado se rechaza", aviso);

			// Los proyectos de antes: versión 1, sin el último byte
			auto viejo = estado;
			viejo[6] = 1;
			viejo.pop_back();
			Motor v(roms, viejo);
			probar("abre los proyectos de la versión anterior", v.placa().edicion() == b.placa().edicion() && v.placa().bateria() == b.placa().bateria() && !v.porCanales());
		}

		for(const auto& roto : {Bytes{1, 2, 3}, Bytes(estado.begin(), estado.end() - 5), Bytes(estado.begin(), estado.begin() + 9)})
		{
			bool aviso = false;
			try { Motor m(roms, roto); } catch(const std::runtime_error&) { aviso = true; }
			probar("un estado dañado se rechaza con un error", aviso);
		}

		// El tamaño del bloque no tiene que cambiar nada. El colchón sí: la nota llega más tarde a la
		// máquina y encuentra los LFOs en otra fase. Ahí se comparan bloques con el mismo colchón.
		const auto enBloques = [&](const unsigned _bloque, const unsigned _colchon)
		{
			Motor m(roms, estado);
			Hilo h(m, "JD800");
			std::vector<float> s;
			for(unsigned i = 0; i < 44100 + _colchon; i += _bloque)
			{
				Eventos entra, sale;
				for(const auto& [cuando, e] : {std::pair{1000u, corto(0x90, 60, 100)}, {1500u, corto(0x90, 67, 100)}, {20000u, corto(0x80, 60, 64)}})
					if(cuando >= i && cuando < i + _bloque)
					{
						entra.push_back(e);
						entra.back().offset = cuando - i;
					}
				const auto* f = h.process(_bloque, _colchon, entra, sale);
				for(unsigned k = 0; k < _bloque; ++k)
				{
					s.push_back(float(f[k].first) * Motor::Escala);
					s.push_back(float(f[k].second) * Motor::Escala);
				}
			}
			s.erase(s.begin(), s.begin() + 2 * _colchon);
			s.resize(2 * 44000);
			return s;
		};
		for(const unsigned colchon : {0u, 441u})
		{
			const auto base = enBloques(512, colchon);
			for(const unsigned bloque : {64u, 333u, 4096u})
				probar("bloques de " + std::to_string(bloque) + " y de 512 suenan idéntico, con colchón de " + std::to_string(colchon), enBloques(bloque, colchon) == base);
		}

		// Demora propia de los sintes: del mensaje MIDI al primer sonido, con un patch de ataque rápido
		{
			Motor m(roms);
			m.addMidiEvent(corto(0xC0, 20));
			m.correrEnSilencio(1500);
			double suma = 0, peor = 0;
			for(int vez = 0; vez < 20; ++vez)
			{
				const auto s = tocar(m, 100 + unsigned(vez));
				size_t i = 0;
				while(i < s.size() && std::abs(s[i]) < 0.002f)
					++i;
				const double ms = double(i / 2) / 44.1;
				suma += ms;
				peor = std::max(peor, ms);
				m.correrEnSilencio(1500);
			}
			printf("       del MIDI al sonido: %.1f ms en promedio, %.1f el peor\n", suma / 20, peor);
			probar("la nota entra enseguida", peor < 15);
		}

		// Un DAW que automatiza el bender en cada muestra no puede atrasar las notas
		{
			Motor m(roms);
			for(int i = 0; i < 44100; ++i)
			{
				if(i % 8 == 0)
					m.addMidiEvent(corto(0xE0, 0, i / 8 % 128));
				m.renderSample();
			}
			m.addMidiEvent(corto(0xE0, 0, 100));
			probar("bender a lo loco: el cable no se atrasa", m.placa().nucleo().cableOcupado() < 4 * Nucleo::EstadosPorMs);
			m.correrEnSilencio(50);
			probar("y llega el último valor", m.placa().controles(0).bender > 130);
		}

		// Tiempo real: lo que espera cada bloque contra lo que dura
		for(const unsigned bloque : {128u, 256u, 512u})
			for(const unsigned colchon : {0u, 441u})
			{
				Motor m(roms);
				Hilo h(m, "JD800");
				using Reloj = std::chrono::steady_clock;
				const auto inicio = Reloj::now();
				unsigned tarde = 0, total = 0;
				double peor = 0;
				for(unsigned i = 0; i < 44100 * 8; i += bloque, ++total)
				{
					const auto toca = inicio + std::chrono::microseconds(uint64_t(i) * 1000000 / 44100);
					while(Reloj::now() < toca)
						std::this_thread::yield();
					Eventos entra, sale;
					const auto antes = i / 5512, ahora = (i + bloque) / 5512;
					if(antes != ahora)
					{
						if(ahora % 4 == 0)
							entra.push_back(corto(0xC0, int(ahora / 4 * 5 % 64)));
						for(const int n : {0, 4, 7})
						{
							entra.push_back(corto(0x80, 47 + int(antes % 24) + n, 64));
							entra.push_back(corto(0x90, 47 + int(ahora % 24) + n, 100));
						}
					}
					const auto t = Reloj::now();
					h.process(bloque, colchon, entra, sale);
					const double ms = std::chrono::duration<double, std::milli>(Reloj::now() - t).count();
					if(i > 44100)	// el primero junta el colchón
					{
						peor = std::max(peor, ms);
						tarde += ms > bloque / 44.1;
					}
				}
				printf("       bloque %3u, colchón %3u: el peor esperó %.1f de %.1f ms, tarde %u de %u\n", bloque, colchon, peor, bloque / 44.1, tarde, total);
			}
	}
	catch(const std::exception& e)
	{
		printf("ERROR: %s\n", e.what());
		return 1;
	}
	printf(g_fallas ? "\n%d FALLAS\n" : "\nTodo bien\n", g_fallas);
	return g_fallas != 0;
}
