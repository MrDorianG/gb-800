// El sinte entero: el JD-800, el JD-990 que le da sonido, y cómo se guardan y recuperan.
// Es lo que usa el plugin. No depende de JUCE.
//
// Los datos de Roland no salen de las ROMs: lo que se guarda son diferencias contra
// la memoria de fábrica, que se vuelve a calcular con el firmware al recuperar.
//
// Licencia: GPL v3.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "placa.h"
#include "puente.h"

#include "synthLib/midiBufferParser.h"
#include "synthLib/midiTypes.h"

namespace jd800
{
	struct Roms
	{
		std::vector<uint8_t> firmware;	// 256 KiB, versión 1.03 del 800
		Roms990 jd990;
		panel::Curvas curvas{};			// medidas con el propio firmware

		// Las busca por contenido. Las instancias que usan la misma carpeta comparten la copia.
		// Lanza std::runtime_error con lo que falta.
		static std::shared_ptr<const Roms> buscar(const std::filesystem::path& _carpeta);
	};

	class Motor
	{
	public:
		using SampleFrame = std::pair<int32_t, int32_t>;	// 18 bits con signo
		static constexpr float Escala = 1.0f / 131072.0f;

		// Arranca los dos sintes: tarda menos de un segundo. Sin _estado, con los patches de fábrica.
		// Lanza std::runtime_error si el estado no se entiende.
		explicit Motor(std::shared_ptr<const Roms> _roms, const std::vector<uint8_t>& _estado = {});

		// --- Sólo el hilo que produce el audio (synthLib::BoardThread) ---
		SampleFrame renderSample();
		void addMidiEvent(const synthLib::SMidiEvent& _e);
		void readMidiOut(std::vector<synthLib::SMidiEvent>& _eventos);

		// --- Cualquier hilo ---
		std::vector<uint8_t> guardar() const;
		void boton(uint8_t _numero, bool _apretado);
		// Si llegan varios movimientos juntos del mismo slider, va sólo el último. No bloquea.
		void slider(uint8_t _numero, uint8_t _posicion) { m_pedidos[_numero & 63] = _posicion & 127; }
		void perilla(int _pasos);
		// Prende o apaga un tone (0 a 3), en LAYER o en ACTIVE. El 800 tiene un solo juego de botones para
		// los dos: si está en el otro modo, antes aprieta LAYER/ACTIVE. En la Special Part no hace nada.
		void tone(bool _activo, unsigned _tone);
		// En Multi, qué toca lo que llega por MIDI. Parte: la elegida, sea cual sea el canal, como el
		// teclado del 800. Canales: cada canal su parte, como el MIDI IN.
		void ponerPorCanales(bool _si);
		bool porCanales() const { return m_porCanales; }
		struct Panel
		{
			panel::Luces luces{};
			// Por número de slider: lo que vale el parámetro y dónde tendría que estar el slider
			std::array<uint8_t, 64> valores{}, posiciones{};
			int palette = -1;					// byte del tone que mueven los de PALETTE
			unsigned parte = 0;					// 0 = Single
			uint8_t capas = 0, activos = 0;		// un bit por tone: cuáles suenan y cuáles mueven los sliders
			unsigned tone = 0;					// el que muestran los sliders: el primero de los activos
			std::array<std::array<uint8_t, panel::TamTone>, 4> tones{};
		};
		Panel estadoPanel() const;
		const panel::Curvas& curvas() const { return m_roms->curvas; }
		Placa::Vidrio vidrio() const;
		std::string error() const;
		// Para cuando el DAW no pide audio: que igual respondan el panel y la pantalla
		void correrEnSilencio(unsigned _ms);

		Placa& placa() { return *m_placa; }		// para las pruebas
		Puente& puente() { return *m_puente; }

	private:
		void ceder();
		void moverSliders();
		void apretarTones();
		void mandar(uint8_t _a, uint8_t _b, uint8_t _c);
		void controlContinuo(uint8_t _a, uint8_t _b, uint8_t _c);
		bool alTeclado(uint8_t _a, uint8_t _b, uint8_t _c);
		std::vector<uint8_t> edicionElegida() const;

		std::shared_ptr<const Roms> m_roms;
		mutable std::mutex m_mutex;		// cuida las dos máquinas
		std::unique_ptr<Placa> m_placa;
		std::unique_ptr<Puente> m_puente;

		std::vector<float> m_audio, m_silencio;
		size_t m_leido = 0;
		// Bender, modulación y aftertouch: el cable MIDI lleva unos 1000 mensajes por segundo.
		// Si el DAW manda más, va sólo el último valor de cada uno.
		std::vector<std::array<uint8_t, 3>> m_continuos;
		std::array<std::atomic<int>, 64> m_pedidos;		// posición que falta mandar, o -1
		struct Mandado { int posicion = -1; unsigned repetidos = 0; };
		std::array<Mandado, 64> m_mandados;				// hasta confirmar que el firmware los tomó
		std::deque<std::pair<bool, unsigned>> m_tones;	// pedidos de LAYER y ACTIVE que esperan su turno
		unsigned m_esperaTone = 0, m_intentosTone = 0;
		int m_ultimoSlider = -1;
		unsigned m_quieto = 0;							// ms desde que se movió
		std::atomic<bool> m_porCanales{false};
		std::array<uint8_t, 128> m_tocada{};			// por dónde entró cada nota: 0 nada, 1 a 16 canal, 17 el teclado
		bool m_pedal = false;							// apretado por el teclado
		int m_canalControles = -1;						// a qué canal fueron bender, modulación y aftertouch
		uint8_t m_movidos = 0;							// cuáles de los tres no están en reposo
		synthLib::MidiBufferParser m_salida{synthLib::MidiEventSource::Device};
	};
}
