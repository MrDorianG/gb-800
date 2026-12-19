// Exporta a WAV las ondas del JD-800 leyéndolas desde las ROMs de ondas del JD-990.
//
// Usa el emulador del chip EP y el descifrado de ROMs de JADE (The Usual Suspects,
// https://github.com/dsp56300/gearmulator, GPL v3). Este archivo también es GPL v3.
//
// No contiene datos de Roland: las ROMs se leen en tiempo de ejecución.

#include "common/romDescramble.h"
#include "custom_chips/ep/ep_emulator.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{
constexpr int kSampleRate = 44100;
constexpr size_t kChipSize = 0x200000;
constexpr int kJd800Waves = 108;	// las primeras 108 del directorio son las del JD-800

// Formato del directorio, ver docs/ondas.md
constexpr size_t kWaveEntry = 60;
constexpr size_t kSampleEntry = 18;

enum LoopMode { kForward = 0, kBidirectional = 1, kOneShot = 2 };

struct Sample
{
	uint32_t start, loop, end;	// el nibble alto es el banco de 1 MiB; loop y end son inclusivos
	int mode;
	int rootKey;
	double tuneCents;			// lo que hay que subir el sample para que rootKey suene afinada

	uint32_t length() const { return end - start + 1; }
	uint32_t loopLength() const { return end - loop + 1; }
};

struct Zone
{
	int highKey;
	int sample;
};

struct Wave
{
	std::string name;
	std::vector<Zone> zones;
};

class WaveRom
{
public:
	explicit WaveRom(const fs::path& _dir)
	{
		for (const char* prefix : {"wa_", "wb_", "wc_"})
		{
			const auto raw = readChip(_dir, prefix);
			const size_t offset = m_data.size();
			m_data.resize(offset + kChipSize);
			rLib::rom::Pcm8::descramble(raw.data(), raw.size(), m_data.data() + offset, kChipSize);
		}
		// Potencia de dos, como lo espera el EP
		m_data.resize(0x800000, 0);

		if (std::string(reinterpret_cast<const char*>(&m_data[0x20]), 6) != "RK_INT")
			throw std::runtime_error("las ROMs no tienen el encabezado esperado (RK_INT)");

		m_sampleCount = be(0x60, 2);
		m_waveCount = be(0x62, 2);
		m_sampleTable = be(0x80, 4);
		m_waveTable = be(0x84, 4);
		if (m_waveCount < kJd800Waves || m_waveTable + m_waveCount * kWaveEntry > 3 * kChipSize ||
			m_sampleTable + m_sampleCount * kSampleEntry > 3 * kChipSize)
			throw std::runtime_error("directorio de ondas inválido");
	}

	const std::vector<uint8_t>& data() const { return m_data; }

	Wave wave(const int _number) const	// 1..108
	{
		const size_t e = m_waveTable + (_number - 1) * kWaveEntry;
		Wave w;
		w.name.assign(reinterpret_cast<const char*>(&m_data[e]), 12);
		while (!w.name.empty() && w.name.back() == ' ')
			w.name.pop_back();
		for (int z = 0; z < 16; ++z)
		{
			const uint32_t s = be(e + 28 + z * 2, 2);
			if (s == 0xffff)
				break;
			if (s >= m_sampleCount)
				throw std::runtime_error("índice de sample inválido en " + w.name);
			w.zones.push_back({m_data[e + 12 + z], static_cast<int>(s)});
		}
		if (w.zones.empty())
			throw std::runtime_error("onda sin samples: " + w.name);
		return w;
	}

	Sample sample(const int _index) const
	{
		const size_t e = m_sampleTable + _index * kSampleEntry;
		Sample s;
		s.start = be(e + 1, 3);
		s.loop = be(e + 4, 3);
		s.end = be(e + 7, 3);
		s.mode = m_data[e + 12];
		s.rootKey = m_data[e + 13];
		// Dos ajustes en décimas de cent, centrados en 1024
		s.tuneCents = (static_cast<int>(be(e + 14, 2)) - 1024 + static_cast<int>(be(e + 16, 2)) - 1024) / 10.0;
		if (s.start > s.loop || s.loop > s.end || (s.start >> 20) != (s.end >> 20))
			throw std::runtime_error("límites de sample inválidos");
		return s;
	}

private:
	static std::vector<uint8_t> readChip(const fs::path& _dir, const std::string& _prefix)
	{
		for (const auto& f : fs::directory_iterator(_dir))
		{
			if (!f.is_regular_file() || f.file_size() != kChipSize)
				continue;
			auto name = f.path().filename().string();
			std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			if (name.rfind(_prefix, 0) != 0)
				continue;
			std::ifstream in(f.path(), std::ios::binary);
			return {std::istreambuf_iterator<char>(in), {}};
		}
		throw std::runtime_error("no encontré la ROM " + _prefix + "*.bin de 2 MiB en " + _dir.string());
	}

	uint32_t be(const size_t _offset, const int _bytes) const
	{
		uint32_t v = 0;
		for (int i = 0; i < _bytes; ++i)
			v = v << 8 | m_data[_offset + i];
		return v;
	}

	std::vector<uint8_t> m_data;
	uint32_t m_sampleCount, m_waveCount, m_sampleTable, m_waveTable;
};

// Programa una voz del EP por sus registros, igual que lo haría el firmware.
class EpVoice
{
public:
	EpVoice(const WaveRom& _rom, const Sample& _s, const double _ratio) : m_ep(std::make_unique<epLib::EPEmulator>())
	{
		m_ep->setROM(_rom.data().data(), _rom.data().size());
		word(0x7c, 0);							// elegir la voz 0
		m_ep->renderFrame(m_out);				// una voz inactiva limpia su estado
		address(0x10, _s.end);
		address(0x14, _s.loop);
		address(0x18, _s.start);
		const auto inc = static_cast<long>(std::lround(_ratio * 0x4000));
		if (inc < 1 || inc > 0xbfff)
			throw std::runtime_error("nota fuera del rango de transposición del EP");
		reg17(0x2c, static_cast<uint32_t>(inc));
		reg17(0x30, 0x2000);					// volumen unitario
		const uint32_t flags = 0x8000 | (_s.start >> 20) << 4 | (_s.mode == kBidirectional ? 4 : 0) | 2;
		reg17(0x38, flags);
		word(0x1c, 1);							// encender la voz 0
	}

	int32_t next()								// 17 bits con signo
	{
		m_ep->renderFrame(m_out);
		return m_out[0];
	}

private:
	void word(const uint16_t _reg, const uint32_t _value)
	{
		m_ep->write(_reg, static_cast<uint8_t>(_value >> 8));
		m_ep->write(_reg + 1, static_cast<uint8_t>(_value));
	}
	void reg17(const uint16_t _reg, const uint32_t _value)
	{
		word(_reg, (_value >> 16) << 15);
		word(_reg + 2, _value & 0xffff);
	}
	void address(const uint16_t _reg, const uint32_t _address)
	{
		const uint32_t v = (_address & 0xfffff) << 1;
		word(_reg, (v & 0x1f) << 11);
		word(_reg + 2, v >> 5);
	}

	std::unique_ptr<epLib::EPEmulator> m_ep;
	int32_t m_out[epLib::EPEmulator::kMaxVoiceCount] = {};
};

std::vector<int32_t> render(const WaveRom& _rom, const Sample& _s, const double _ratio, const size_t _frames)
{
	EpVoice v(_rom, _s, _ratio);
	std::vector<int32_t> out(_frames);
	for (auto& x : out)
		x = v.next();
	return out;
}

void put(std::ofstream& _f, const uint32_t _value, const int _bytes)
{
	for (int i = 0; i < _bytes; ++i)
		_f.put(static_cast<char>(_value >> (8 * i)));
}

// WAV mono de 24 bits. Si _loop no es nulo, agrega el bloque "smpl" con los puntos de loop.
void writeWav(const fs::path& _path, const std::vector<int32_t>& _audio, const Sample* _loop)
{
	std::ofstream f(_path, std::ios::binary);
	const auto bytes = static_cast<uint32_t>(_audio.size() * 3);
	const uint32_t pad = bytes & 1;
	const uint32_t smpl = _loop ? 8 + 36 + 24 : 0;
	f << "RIFF"; put(f, 4 + 24 + 8 + bytes + pad + smpl, 4); f << "WAVEfmt ";
	put(f, 16, 4); put(f, 1, 2); put(f, 1, 2); put(f, kSampleRate, 4); put(f, kSampleRate * 3, 4); put(f, 3, 2); put(f, 24, 2);
	f << "data"; put(f, bytes, 4);
	for (const auto x : _audio)
		put(f, static_cast<uint32_t>(std::clamp(x, -0x10000, 0xffff) * 128), 3);
	if (pad)
		f.put(0);
	if (_loop)
	{
		// Altura real del sample = nota base menos el ajuste
		const double pitch = _loop->rootKey - _loop->tuneCents / 100.0;
		const double unity = std::floor(pitch);
		f << "smpl"; put(f, 36 + 24, 4);
		put(f, 0, 4); put(f, 0, 4); put(f, 1000000000u / kSampleRate, 4);
		put(f, static_cast<uint32_t>(unity), 4); put(f, static_cast<uint32_t>((pitch - unity) * 4294967295.0), 4);
		put(f, 0, 4); put(f, 0, 4); put(f, 1, 4); put(f, 0, 4);
		put(f, 0, 4); put(f, _loop->mode == kBidirectional ? 1 : 0, 4);
		put(f, _loop->loop - _loop->start, 4); put(f, _loop->end - _loop->start, 4); put(f, 0, 4); put(f, 0, 4);
	}
	if (!f)
		throw std::runtime_error("no pude escribir " + _path.string());
}

const Zone& zoneFor(const Wave& _w, const int _note)
{
	for (const auto& z : _w.zones)
		if (_note <= z.highKey)
			return z;
	return _w.zones.back();
}

double ratioFor(const Sample& _s, const int _note)
{
	return std::pow(2.0, (_note - _s.rootKey) / 12.0 + _s.tuneCents / 1200.0);
}

void exportWave(const WaveRom& _rom, const int _number, const int _note, const double _seconds, const fs::path& _out)
{
	const auto w = _rom.wave(_number);
	const auto& z = zoneFor(w, _note);
	const auto s = _rom.sample(z.sample);

	auto name = w.name;
	for (auto& c : name)
		if (!std::isalnum(static_cast<unsigned char>(c)))
			c = '_';
	char prefix[8];
	std::snprintf(prefix, sizeof(prefix), "%03d_", _number);

	// 1) El sample a su velocidad original, con los puntos de loop guardados en el WAV
	writeWav(_out / (prefix + name + "_sample.wav"), render(_rom, s, 1.0, s.length()), s.mode == kOneShot ? nullptr : &s);

	// 2) Una nota sostenida: el loop lo hace el EP
	auto note = render(_rom, s, ratioFor(s, _note), static_cast<size_t>(_seconds * kSampleRate));
	const size_t fade = std::min<size_t>(note.size(), kSampleRate / 20);
	for (size_t i = 0; i < fade; ++i)
		note[note.size() - 1 - i] = static_cast<int32_t>(static_cast<int64_t>(note[note.size() - 1 - i]) * static_cast<int64_t>(i) / static_cast<int64_t>(fade));
	writeWav(_out / (prefix + name + "_nota" + std::to_string(_note) + ".wav"), note, nullptr);

	static const char* const modes[] = {"normal", "ida y vuelta", "sin loop"};
	std::printf("%3d %-12s sample %3d  banco %u  largo %6u  loop %6u (%s)  nota base %d  ajuste %+.1f cents\n", _number, w.name.c_str(),
		z.sample, s.start >> 20, s.length(), s.loopLength(), modes[std::min(s.mode, 2)], s.rootKey, s.tuneCents);
}

// Reproduce cada sample en el EP y comprueba que el loop se repita idéntico, sin deriva ni saturación.
int verify(const WaveRom& _rom)
{
	int samples = 0, failures = 0, waves = 0;
	std::vector<bool> seen(0x10000, false);
	for (int n = 1; n <= kJd800Waves; ++n, ++waves)
	{
		const auto w = _rom.wave(n);
		for (const auto& z : w.zones)
		{
			if (seen[z.sample])
				continue;
			seen[z.sample] = true;
			++samples;
			const auto s = _rom.sample(z.sample);
			const size_t period = static_cast<size_t>(s.loopLength()) * (s.mode == kBidirectional ? 2 : 1);
			const size_t lead = s.loop - s.start;
			const auto a = render(_rom, s, 1.0, lead + period * 3);
			bool ok = true;
			for (size_t i = lead; i < lead + period && ok; ++i)
				ok = a[i] == a[i + period] && a[i] == a[i + period * 2];
			int32_t peak = 0;
			for (const auto x : a)
				peak = std::max(peak, std::abs(x));
			ok = ok && peak > 0;
			if (!ok)
			{
				++failures;
				std::printf("FALLA onda %d (%s), sample %d, modo %d, pico %d\n", n, w.name.c_str(), z.sample, s.mode, peak);
			}
		}
	}
	std::printf("%d ondas, %d samples revisados, %d fallas\n", waves, samples, failures);
	return failures ? 1 : 0;
}
}	// namespace

int main(const int _argc, char* _argv[])
{
	try
	{
		if (_argc >= 3 && std::string(_argv[2]) == "--verificar")
			return verify(WaveRom(_argv[1]));
		if (_argc < 4)
		{
			std::puts("Uso:\n"
				"  exportar_ondas <carpeta ROMs 990> --verificar\n"
				"  exportar_ondas <carpeta ROMs 990> <carpeta salida> <onda 1-108 | todas> [onda...]\n"
				"Exporta la nota 60 (Do central) durante 4 segundos.");
			return 2;
		}
		const WaveRom rom(_argv[1]);
		const fs::path out(_argv[2]);
		fs::create_directories(out);
		std::vector<int> list;
		for (int i = 3; i < _argc; ++i)
		{
			if (std::string(_argv[i]) == "todas")
				for (int n = 1; n <= kJd800Waves; ++n)
					list.push_back(n);
			else
				list.push_back(std::atoi(_argv[i]));
		}
		for (const auto n : list)
		{
			if (n < 1 || n > kJd800Waves)
				throw std::runtime_error("la onda tiene que estar entre 1 y 108");
			exportWave(rom, n, 60, 4.0, out);
		}
		return 0;
	}
	catch (const std::exception& e)
	{
		std::fprintf(stderr, "Error: %s\n", e.what());
		return 1;
	}
}
