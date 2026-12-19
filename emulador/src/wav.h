// WAV estéreo de 16 bits. Licencia: GPL v3.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace jd800
{
	inline bool guardarWav(const std::string& _archivo, const std::vector<float>& _audio, const unsigned _frecuencia)
	{
		std::ofstream f(_archivo, std::ios::binary);
		const auto num = [&](const uint32_t _v, const int _bytes) { for(int i = 0; i < _bytes; ++i) f.put(char(_v >> (8 * i))); };
		const auto bytes = uint32_t(_audio.size() * 2);
		f << "RIFF"; num(36 + bytes, 4); f << "WAVEfmt "; num(16, 4); num(1, 2); num(2, 2);
		num(_frecuencia, 4); num(_frecuencia * 4, 4); num(4, 2); num(16, 2); f << "data"; num(bytes, 4);
		for(const auto x : _audio)
			num(uint16_t(int16_t(std::lround(std::clamp(x, -1.0f, 1.0f) * 32767))), 2);
		return bool(f);
	}
}
