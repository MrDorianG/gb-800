// JD-800 en vivo: corre a velocidad real, conectado a los puertos MIDI de Windows.
// Con la carpeta de ROMs del JD-990, además suena.
// Licencia: GPL v3.
#include "audio_windows.h"
#include "midi_windows.h"
#include "puente.h"
#include "wav.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <conio.h>

#include <chrono>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <exception>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <thread>

using namespace jd800;

static void listar()
{
	printf("Entradas MIDI:\n");
	for(const auto& n : MidiWindows::entradas())
		printf("  \"%s\"\n", n.c_str());
	printf("Salidas MIDI:\n");
	for(const auto& n : MidiWindows::salidas())
		printf("  \"%s\"\n", n.c_str());
}

struct Contador { uint64_t entrada = 0, salida = 0, atraso = 0; std::string ultimo, audio; float pico = 0; };

static void dibujar(Placa& _p, const Contador& _c)
{
	printf("\x1b[H");
	printf(" +------------------------+   +------------------+\x1b[K\n");
	for(unsigned l = 0; l < 2; ++l)
		printf(" | %s |   | %s |\x1b[K\n", _p.pantalla(0, l).c_str(), _p.pantalla(1, l).c_str());
	printf(" +------------------------+   +------------------+\x1b[K\n\x1b[K\n");
	printf(" Cutoff dentro del firmware:");
	for(unsigned t = 0; t < 4; ++t)
		printf("  %c = %3u", 'A' + t, _p.parametroTone(t, Placa::ParamCutoff));
	printf("\x1b[K\n MIDI: entraron %llu bytes, salieron %llu\x1b[K\n", (unsigned long long)_c.entrada, (unsigned long long)_c.salida);
	printf(" Último SysEx recibido: %s\x1b[K\n\x1b[K\n", _c.ultimo.c_str());
	printf(" 1-8 patch   F1-F8 banco   S single   M multi   flechas izq/der parámetro\x1b[K\n");
	printf(" + (YES)   - (NO)   X exit   C MIDI   T tune   Esc salir\x1b[K\n");
	printf(" Espacio: tocar un Do   Audio: %s", _c.audio.c_str());
	if(_c.pico > 0)
		printf("   nivel %5.1f dB", 20 * std::log10(_c.pico));
	printf("\x1b[K\n");
	if(_c.atraso)
		printf(" La PC no llegó a tiempo real: %llu ms perdidos\x1b[K\n", (unsigned long long)_c.atraso);
	fflush(stdout);
}

// Tecla de la PC -> número de botón del panel. Las especiales llevan 0x100.
static const std::map<int, int> g_teclas = {
	{'1', 0x26}, {'2', 0x3E}, {'3', 0x3B}, {'4', 0x22}, {'5', 0x3A}, {'6', 0x39}, {'7', 0x20}, {'8', 0x38},
	{0x13B, 0x0E}, {0x13C, 0x0B}, {0x13D, 0x23}, {0x13E, 0x0A}, {0x13F, 0x09}, {0x140, 0x21}, {0x141, 0x08}, {0x142, 0x0C},
	{'s', 0x2D}, {'m', 0x2C}, {'x', 0x18}, {'c', 0x05}, {'t', 0x15},
	{'+', 0x19}, {'y', 0x19}, {'-', 0x30}, {'n', 0x30}, {0x14B, 0x1F}, {0x14D, 0x1E}};

int main(const int _argc, char** _argv)
{
	SetConsoleOutputCP(CP_UTF8);
	std::string firmware, roms990, grabar, entrada = "JD800 IN", salida = "JD800 OUT";
	unsigned segundos = 0;
	for(int i = 1; i < _argc; ++i)
	{
		const auto es = [&](const char* _o) { return !strcmp(_argv[i], _o) && i + 1 < _argc; };
		if(!strcmp(_argv[i], "--puertos")) { listar(); return 0; }
		else if(es("--entrada")) entrada = _argv[++i];
		else if(es("--salida")) salida = _argv[++i];
		else if(es("--segundos")) segundos = unsigned(atoi(_argv[++i]));
		else if(es("--grabar")) grabar = _argv[++i];
		else if(firmware.empty()) firmware = _argv[i];
		else roms990 = _argv[i];
	}
	if(firmware.empty())
	{
		printf("Uso: jd800_vivo <firmware> [carpeta con las ROMs del JD-990]\n"
			"     [--entrada \"JD800 IN\"] [--salida \"JD800 OUT\"] [--segundos n] [--grabar archivo.wav]\n"
			"     Sin las ROMs del JD-990 no hay sonido.\n"
			"     jd800_vivo --puertos   lista los puertos MIDI\n");
		return 2;
	}
	try
	{
		if(entrada == salida)
			throw std::runtime_error("La entrada y la salida no pueden ser el mismo puerto: en loopMIDI el sinte se escucharía a sí mismo");
		std::ifstream f(firmware, std::ios::binary);
		if(!f)
			throw std::runtime_error("No pude abrir el firmware");
		Placa p(std::vector<uint8_t>(std::istreambuf_iterator<char>(f), {}));
		MidiWindows midi(entrada, salida);
		Contador c;
		std::unique_ptr<Puente> puente;
		std::unique_ptr<AudioWindows> audio;
		std::vector<float> cola, grabado;
		if(!roms990.empty())
		{
			printf("Arrancando el motor de sonido...\n");
			puente = std::make_unique<Puente>(p, Roms990::leer(roms990));
			audio = std::make_unique<AudioWindows>(Puente::Frecuencia);
		}
		else
			c.audio = "apagado, faltan las ROMs del JD-990";
		const auto avanzar = [&](const uint64_t _ms)
		{
			if(!puente)
				return p.correr(_ms);
			const auto desde = cola.size();
			puente->correr(_ms, cola);
			for(size_t i = desde; i < cola.size(); ++i)
				c.pico = std::max(c.pico, std::abs(cola[i]));
			if(!grabar.empty())
				grabado.insert(grabado.end(), cola.begin() + ptrdiff_t(desde), cola.end());
		};
		p.midiSalida() = [&](const uint8_t _b) { ++c.salida; midi.enviar(_b); };

		const auto consola = GetStdHandle(STD_OUTPUT_HANDLE);
		DWORD modo = 0;
		if(GetConsoleMode(consola, &modo))
			SetConsoleMode(consola, modo | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
		printf("\x1b[2J");

		// La memoria con batería arranca vacía: se acepta la carga de los patches de fábrica
		avanzar(3500);
		p.boton(Placa::BotonConfirmar, true);
		avanzar(100);
		p.boton(Placa::BotonConfirmar, false);
		cola.clear();
		grabado.clear();

		using Reloj = std::chrono::steady_clock;
		auto inicio = Reloj::now();
		uint64_t corridos = 0, dibujado = 0, soltarNota = 0;
		std::vector<std::pair<uint64_t, uint8_t>> sueltas;	// cuándo soltar cada botón
		std::string sysex;
		bool salir = false;
		while(!salir && !p.nucleo().error() && (!segundos || corridos < uint64_t(segundos) * 1000))
		{
			auto real = uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(Reloj::now() - inicio).count());
			if(audio)	// con sonido manda el reloj de la placa de audio, no el de Windows
			{
				const auto lugar = audio->lugar(), espera = cola.size() / 2;
				real = corridos + (lugar > espera ? (lugar - espera) * 1000 / Puente::Frecuencia : 0);
			}
			if(real > corridos + 500)	// la PC se colgó un rato: se salta, no se acelera
			{
				const auto perdido = real - corridos - 10;
				c.atraso += perdido;
				inicio += std::chrono::milliseconds(perdido);
				continue;
			}
			for(const auto b : midi.recibir())
			{
				++c.entrada;
				p.midiEntrada(b);
				if(b >= 0xF8)
					continue;
				if(b == 0xF0)
					sysex.clear();
				if(b == 0xF0 || !sysex.empty())
				{
					char t[4];
					snprintf(t, sizeof(t), "%02X ", b);
					if(sysex.size() < 60)
						sysex += t;
					if(b == 0xF7)
					{
						c.ultimo.swap(sysex);
						sysex.clear();
					}
				}
			}
			while(corridos < real)
			{
				avanzar(1);
				++corridos;
			}
			if(audio)
			{
				audio->enviar(cola);
				char t[80];
				snprintf(t, sizeof(t), "%.0f ms en cola, %u cortes", audio->demoraMs(), audio->cortes());
				c.audio = t;
			}
			if(corridos >= dibujado + 50)
			{
				dibujado = corridos;
				dibujar(p, c);
				c.pico = 0;
			}
			if(soltarNota && corridos >= soltarNota)
			{
				soltarNota = 0;
				for(const int b : {0x80, 60, 64})
					p.midiEntrada(uint8_t(b));
			}
			for(size_t i = 0; i < sueltas.size();)
				if(sueltas[i].first <= corridos)
				{
					p.boton(sueltas[i].second, false);
					sueltas.erase(sueltas.begin() + ptrdiff_t(i));
				}
				else
					++i;
			while(_kbhit())
			{
				int t = _getch();
				if(t == 0 || t == 0xE0)
					t = 0x100 + _getch();
				else if(t >= 'A' && t <= 'Z')
					t += 32;
				if(t == 27)
					salir = true;
				else if(t == ' ' && !soltarNota)
				{
					for(const int b : {0x90, 60, 100})
						p.midiEntrada(uint8_t(b));
					soltarNota = corridos + 1000;
				}
				else if(const auto it = g_teclas.find(t); it != g_teclas.end())
				{
					const auto numero = uint8_t(it->second);
					p.boton(numero, true);
					sueltas.push_back({corridos + 60, numero});
				}
			}
			if(audio)
				audio->esperar(5);
			else
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
		dibujar(p, c);
		if(!grabar.empty() && puente)
			printf("%s %s\n", guardarWav(grabar, grabado, Puente::Frecuencia) ? "Grabado en" : "No pude escribir", grabar.c_str());
		if(p.nucleo().error())
			throw std::runtime_error(p.nucleo().textoError());
	}
	catch(const std::exception& e)
	{
		printf("ERROR: %s\n\n", e.what());
		if(!strncmp(e.what(), "No existe", 9))
			listar();
		return 1;
	}
	return 0;
}
