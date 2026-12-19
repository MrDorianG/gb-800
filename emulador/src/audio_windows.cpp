#include "audio_windows.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>

#define NOMINMAX
#include <windows.h>
#include <audioclient.h>
#include <avrt.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

namespace jd800
{
	static void revisar(const HRESULT _r, const char* _que)
	{
		if(FAILED(_r))
		{
			char t[32];
			snprintf(t, sizeof(t), " (0x%08lX)", (unsigned long)_r);
			throw std::runtime_error(std::string("Audio: ") + _que + t);
		}
	}

	struct AudioWindows::Interno
	{
		ComPtr<IAudioClient> cliente;
		ComPtr<IAudioRenderClient> salida;
		HANDLE evento = nullptr, prioridad = nullptr;
		UINT32 capacidad = 0, objetivo = 0;
		unsigned frecuencia = 0, cortes = 0;
		bool com = false, sonando = false;

		~Interno()
		{
			if(cliente)
				cliente->Stop();
			salida.Reset();
			cliente.Reset();
			if(prioridad)
				AvRevertMmThreadCharacteristics(prioridad);
			if(evento)
				CloseHandle(evento);
			if(com)
				CoUninitialize();
		}
		UINT32 ocupado()
		{
			UINT32 n = 0;
			revisar(cliente->GetCurrentPadding(&n), "se perdió la salida");
			return n;
		}
	};

	AudioWindows::AudioWindows(const unsigned _frecuencia) : m(std::make_unique<Interno>())
	{
		m->frecuencia = _frecuencia;
		m->com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
		ComPtr<IMMDeviceEnumerator> lista;
		ComPtr<IMMDevice> placa;
		revisar(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&lista)), "no pude abrir Windows Audio");
		revisar(lista->GetDefaultAudioEndpoint(eRender, eConsole, &placa), "no hay una salida de audio");
		revisar(placa->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &m->cliente), "no pude abrir la salida");

		WAVEFORMATEX f{};
		f.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
		f.nChannels = 2;
		f.nSamplesPerSec = _frecuencia;
		f.wBitsPerSample = 32;
		f.nBlockAlign = 8;
		f.nAvgBytesPerSec = _frecuencia * 8;
		// Windows convierte a la frecuencia de la placa si hace falta
		const DWORD opciones = AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
		revisar(m->cliente->Initialize(AUDCLNT_SHAREMODE_SHARED, opciones, 600000, 0, &f, nullptr), "la placa no aceptó el formato");	// 60 ms
		m->evento = CreateEventW(nullptr, FALSE, FALSE, nullptr);
		revisar(m->cliente->SetEventHandle(m->evento), "no pude preparar el aviso");
		revisar(m->cliente->GetBufferSize(&m->capacidad), "no pude leer el tamaño");
		revisar(m->cliente->GetService(IID_PPV_ARGS(&m->salida)), "no pude abrir la escritura");
		// Que Windows no le saque el procesador al sinte por cualquier cosa. Si no se puede, sigue igual.
		DWORD indice = 0;
		m->prioridad = AvSetMmThreadCharacteristicsW(L"Pro Audio", &indice);
		m->objetivo = std::min(m->capacidad, _frecuencia * 45 / 1000);	// 45 ms en cola
	}

	AudioWindows::~AudioWindows() = default;

	size_t AudioWindows::lugar()
	{
		const auto n = m->ocupado();
		if(m->sonando && n == 0)
			++m->cortes;
		return n < m->objetivo ? m->objetivo - n : 0;
	}

	void AudioWindows::esperar(const unsigned _ms) { WaitForSingleObject(m->evento, _ms); }

	void AudioWindows::enviar(std::vector<float>& _audio)
	{
		const auto cuadros = UINT32(std::min<size_t>(_audio.size() / 2, m->capacidad - m->ocupado()));
		if(cuadros)
		{
			BYTE* destino = nullptr;
			revisar(m->salida->GetBuffer(cuadros, &destino), "se perdió la salida");
			std::memcpy(destino, _audio.data(), cuadros * size_t(8));
			revisar(m->salida->ReleaseBuffer(cuadros, 0), "se perdió la salida");
			_audio.erase(_audio.begin(), _audio.begin() + ptrdiff_t(cuadros) * 2);
		}
		if(!m->sonando)
		{
			revisar(m->cliente->Start(), "no arrancó");
			m->sonando = true;
		}
	}

	unsigned AudioWindows::cortes() const { return m->cortes; }
	double AudioWindows::demoraMs() const { return 1000.0 * m->objetivo / m->frecuencia; }
}
