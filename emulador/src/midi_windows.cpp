#include "midi_windows.h"

#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>

#include <array>
#include <deque>
#include <mutex>
#include <stdexcept>

namespace jd800
{
	namespace
	{
		std::string aUtf8(const wchar_t* _w)
		{
			char b[128]{};
			WideCharToMultiByte(CP_UTF8, 0, _w, -1, b, sizeof(b) - 1, nullptr, nullptr);
			return b;
		}

		unsigned buscar(const std::vector<std::string>& _lista, const std::string& _nombre, const char* _cual)
		{
			for(unsigned i = 0; i < _lista.size(); ++i)
				if(_lista[i] == _nombre)
					return i;
			throw std::runtime_error(std::string("No existe el puerto MIDI de ") + _cual + " \"" + _nombre + "\"");
		}

		unsigned largo(const uint8_t _estado)
		{
			if(_estado >= 0xF0)
				return _estado == 0xF2 ? 3 : _estado == 0xF1 || _estado == 0xF3 ? 2 : 1;
			return (_estado & 0xE0) == 0xC0 ? 2 : 3;
		}
	}

	std::vector<uint8_t> ArmadorMidi::agregar(const uint8_t _byte)
	{
		if(_byte >= 0xF8)
			return {_byte};		// tiempo real: puede caer en medio de otro mensaje
		if(_byte == 0xF7)
		{
			if(m_estado != 0xF0)
				return {};
			m_mensaje.push_back(_byte);
			m_estado = 0;
			return std::move(m_mensaje);
		}
		if(_byte & 0x80)
		{
			m_estado = _byte;
			m_mensaje = {_byte};
		}
		else
		{
			if(!m_estado)
				return {};
			if(m_mensaje.empty())
				m_mensaje = {m_estado};
			m_mensaje.push_back(_byte);
		}
		if(m_estado == 0xF0 || m_mensaje.size() < largo(m_estado))
			return {};
		if(m_estado >= 0xF0)
			m_estado = 0;
		auto r = std::move(m_mensaje);
		m_mensaje.clear();
		return r;
	}

	struct MidiWindows::Interno
	{
		HMIDIIN entrada = nullptr;
		HMIDIOUT salida = nullptr;
		std::mutex cerrojo;
		std::vector<uint8_t> recibido;
		std::vector<MIDIHDR*> usados;	// buffers de SysEx que hay que devolverle a Windows
		std::array<MIDIHDR, 16> cabezas{};
		std::array<std::array<char, 4096>, 16> buffers{};
		ArmadorMidi armador;
		struct Envio { MIDIHDR cabeza{}; std::vector<uint8_t> datos; };
		std::deque<std::unique_ptr<Envio>> envios;

		// Corre en un hilo de Windows: sólo copia y anota
		static void CALLBACK llego(HMIDIIN, const UINT _msg, const DWORD_PTR _yo, const DWORD_PTR _a, DWORD_PTR)
		{
			auto& m = *reinterpret_cast<Interno*>(_yo);
			const std::lock_guard g(m.cerrojo);
			if(_msg == MIM_DATA)
			{
				const auto estado = uint8_t(_a);
				for(unsigned i = 0; i < largo(estado); ++i)
					m.recibido.push_back(uint8_t(_a >> (8 * i)));
			}
			else if(_msg == MIM_LONGDATA || _msg == MIM_LONGERROR)
			{
				auto* c = reinterpret_cast<MIDIHDR*>(_a);
				m.recibido.insert(m.recibido.end(), c->lpData, c->lpData + c->dwBytesRecorded);
				m.usados.push_back(c);
			}
		}

		void limpiarEnvios()
		{
			while(!envios.empty() && (envios.front()->cabeza.dwFlags & MHDR_DONE))
			{
				midiOutUnprepareHeader(salida, &envios.front()->cabeza, sizeof(MIDIHDR));
				envios.pop_front();
			}
		}
	};

	std::vector<std::string> MidiWindows::entradas()
	{
		std::vector<std::string> r;
		for(UINT i = 0; i < midiInGetNumDevs(); ++i)
		{
			MIDIINCAPSW c{};
			midiInGetDevCapsW(i, &c, sizeof(c));
			r.push_back(aUtf8(c.szPname));
		}
		return r;
	}

	std::vector<std::string> MidiWindows::salidas()
	{
		std::vector<std::string> r;
		for(UINT i = 0; i < midiOutGetNumDevs(); ++i)
		{
			MIDIOUTCAPSW c{};
			midiOutGetDevCapsW(i, &c, sizeof(c));
			r.push_back(aUtf8(c.szPname));
		}
		return r;
	}

	MidiWindows::MidiWindows(const std::string& _entrada, const std::string& _salida) : m(std::make_unique<Interno>())
	{
		const auto e = buscar(entradas(), _entrada, "entrada");
		const auto s = buscar(salidas(), _salida, "salida");
		if(midiOutOpen(&m->salida, s, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
			throw std::runtime_error("No pude abrir \"" + _salida + "\". ¿Lo está usando otro programa?");
		if(midiInOpen(&m->entrada, e, DWORD_PTR(&Interno::llego), DWORD_PTR(m.get()), CALLBACK_FUNCTION) != MMSYSERR_NOERROR)
		{
			midiOutClose(m->salida);
			throw std::runtime_error("No pude abrir \"" + _entrada + "\". ¿Lo está usando otro programa?");
		}
		for(size_t i = 0; i < m->cabezas.size(); ++i)
		{
			m->cabezas[i].lpData = m->buffers[i].data();
			m->cabezas[i].dwBufferLength = DWORD(m->buffers[i].size());
			midiInPrepareHeader(m->entrada, &m->cabezas[i], sizeof(MIDIHDR));
			midiInAddBuffer(m->entrada, &m->cabezas[i], sizeof(MIDIHDR));
		}
		midiInStart(m->entrada);
	}

	MidiWindows::~MidiWindows()
	{
		midiInStop(m->entrada);
		midiInReset(m->entrada);
		for(auto& c : m->cabezas)
			midiInUnprepareHeader(m->entrada, &c, sizeof(MIDIHDR));
		midiInClose(m->entrada);
		midiOutReset(m->salida);
		m->limpiarEnvios();
		midiOutClose(m->salida);
	}

	std::vector<uint8_t> MidiWindows::recibir()
	{
		std::vector<uint8_t> r;
		std::vector<MIDIHDR*> usados;
		{
			const std::lock_guard g(m->cerrojo);
			r.swap(m->recibido);
			usados.swap(m->usados);
		}
		for(auto* c : usados)
			midiInAddBuffer(m->entrada, c, sizeof(MIDIHDR));
		return r;
	}

	void MidiWindows::enviar(const uint8_t _byte)
	{
		auto msj = m->armador.agregar(_byte);
		if(msj.empty())
			return;
		if(msj[0] != 0xF0)
		{
			DWORD d = 0;
			for(size_t i = 0; i < msj.size(); ++i)
				d |= DWORD(msj[i]) << (8 * i);
			midiOutShortMsg(m->salida, d);
			return;
		}
		m->limpiarEnvios();
		auto& e = *m->envios.emplace_back(std::make_unique<Interno::Envio>());
		e.datos = std::move(msj);
		e.cabeza.lpData = reinterpret_cast<char*>(e.datos.data());
		e.cabeza.dwBufferLength = e.cabeza.dwBytesRecorded = DWORD(e.datos.size());
		midiOutPrepareHeader(m->salida, &e.cabeza, sizeof(MIDIHDR));
		if(midiOutLongMsg(m->salida, &e.cabeza, sizeof(MIDIHDR)) != MMSYSERR_NOERROR)
		{
			midiOutUnprepareHeader(m->salida, &e.cabeza, sizeof(MIDIHDR));
			m->envios.pop_back();
		}
	}
}
