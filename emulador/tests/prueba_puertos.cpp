// Hace de editor: habla con jd800_vivo por los puertos de loopMIDI.
// Correrla con el emulador ya andando. No forma parte de ctest.
// Licencia: GPL v3.
#include "midi_windows.h"

#include <chrono>
#include <cstdio>
#include <exception>
#include <thread>

using namespace jd800;
using Bytes = std::vector<uint8_t>;

static Bytes sysex(const uint8_t _comando, const Bytes& _cuerpo)
{
	Bytes m{0xF0, 0x41, 0x10, 0x3D, _comando};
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

int main()
{
	try
	{
		MidiWindows editor("JD800 OUT", "JD800 IN");
		const auto mandar = [&](const Bytes& _m) { for(const auto b : _m) editor.enviar(b); };
		const auto pedir = [&](const unsigned _ms)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(_ms));
			Bytes r;
			for(const auto b : editor.recibir())
				if(b < 0xF8)
					r.push_back(b);
			return r;
		};
		pedir(100);
		int fallas = 0;
		for(const int v : {0, 25, 50, 75, 100, 42})
		{
			const auto valor = uint8_t(v);
			mandar(sysex(0x12, {0x00, 0x01, 0x05, valor}));
			mandar(sysex(0x11, {0x00, 0x01, 0x05, 0x00, 0x00, 0x01}));
			const bool bien = pedir(150) == sysex(0x12, {0x00, 0x01, 0x05, valor});
			printf("%s  cutoff %u: ida y vuelta\n", bien ? "bien " : "FALLA", valor);
			fallas += !bien;
		}
		mandar(sysex(0x11, {0x00, 0x00, 0x00, 0x00, 0x03, 0x00}));
		const auto patch = pedir(1000);
		printf("%s  patch entero: %u bytes\n", patch.size() == 404 ? "bien " : "FALLA", unsigned(patch.size()));
		fallas += patch.size() != 404;
		return fallas ? 1 : 0;
	}
	catch(const std::exception& e)
	{
		printf("ERROR: %s\n", e.what());
		return 1;
	}
}
