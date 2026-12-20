// El sinte como plugin.
//
//   hilo del DAW   processBlock: pide muestras y entrega MIDI, nunca arranca nada
//   hilo "JD800"   corre los dos sintes, unos ms adelantado (synthLib::BoardThread, de JADE)
//   hilo armador   arranca el sinte cuando se elige la carpeta o se abre un proyecto
//
// Licencia: GPL v3.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <atomic>
#include <bitset>
#include <memory>
#include <mutex>
#include <vector>

#include "motor.h"
#include "synthLib/boardThread.h"

class Procesador;

// Un slider del panel, para que el DAW lo automatice. Es el slider, no el parámetro: mueve los
// tones que estén activos. Cuando cambia el patch, se acomoda solo y le avisa al DAW.
class Deslizador final : public juce::AudioProcessorParameterWithID
{
public:
	Deslizador(Procesador& _p, const jd800::panel::Deslizador& _d);
	float getValue() const override { return float(m_posicion) / 127.0f; }
	void setValue(float _v) override;
	float getDefaultValue() const override { return 0; }
	int getNumSteps() const override { return 128; }
	juce::String getText(float _v, int) const override;
	float getValueForText(const juce::String& _t) const override;

	int posicion() const { return m_posicion; }
	// Desde el patch, sin mover nada. Cierto si cambió.
	bool seguir(const jd800::Motor& _m, const jd800::Motor::Panel& _e);

	const jd800::panel::Deslizador dato;

private:
	Procesador& m_p;
	std::atomic<int> m_posicion{0};
	std::atomic<juce::uint32> m_movido{0};
};

// Color de las dos pantallas de cristal líquido. Se guarda con el proyecto.
enum class ColorLcd : uint8_t { Naranja = 0, Verde = 1, Azul = 2 };
inline ColorLcd siguiente(const ColorLcd _c) { return ColorLcd((uint8_t(_c) + 1) % 3); }

class Procesador final : public juce::AudioProcessor, juce::Thread, juce::Timer
{
public:
	// Adelanto del sinte sobre el DAW. Al cambiar de patch los efectos se recompilan y por
	// unos 20 ms cuestan más: sin esto, con bloques chicos se corta el sonido.
	static constexpr unsigned Colchon = 441;	// 10 ms

	Procesador();
	~Procesador() override;

	void prepareToPlay(double _frecuencia, int _bloque) override;
	void releaseResources() override {}
	void processBlock(juce::AudioBuffer<float>& _audio, juce::MidiBuffer& _midi) override;
	void reset() override { m_callar = true; }
	bool isBusesLayoutSupported(const BusesLayout& _b) const override { return _b.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }

	void getStateInformation(juce::MemoryBlock& _datos) override;
	void setStateInformation(const void* _datos, int _tam) override;

	const juce::String getName() const override { return JucePlugin_Name; }
	bool acceptsMidi() const override { return true; }
	bool producesMidi() const override { return true; }
	double getTailLengthSeconds() const override { return 10; }
	int getNumPrograms() override { return 1; }
	int getCurrentProgram() override { return 0; }
	void setCurrentProgram(int) override {}
	const juce::String getProgramName(int) override { return {}; }
	void changeProgramName(int, const juce::String&) override {}
	bool hasEditor() const override { return true; }
	juce::AudioProcessorEditor* createEditor() override;

	// --- Para la ventana ---
	juce::File carpeta() const;
	void elegirCarpeta(const juce::File& _carpeta);
	juce::String aviso() const;			// vacío si está todo bien
	bool armando() const { return m_armando; }
	// El sinte en uso, o nulo. Mantiene vivo lo que devuelve.
	std::shared_ptr<jd800::Motor> motor() const;
	// Si el DAW no pide audio hace rato, la ventana hace andar el sinte
	void latir(unsigned _ms);
	juce::MidiKeyboardState teclado;
	Deslizador* deslizador(uint8_t _numero) const;
	void mover(uint8_t _numero, int _posicion) { m_pedidos[_numero & 63] = _posicion; }	// cualquier hilo, sin bloquear
	// Acomoda los parámetros a lo que dice el patch
	void sincronizar();
	ColorLcd colorLcd() const { return ColorLcd(m_color.load()); }
	void setColorLcd(const ColorLcd _c) { m_color = uint8_t(_c); }

	// --- Ajustes de la máquina: sólo la carpeta de las ROMs ---
	static juce::PropertiesFile::Options opciones();
	static std::array<juce::PropertiesFile::Options, 2> opcionesViejas();	// las de GD-800 y Emulador JD-800, sus nombres anteriores
	// La ruta guardada; si sólo está en los ajustes viejos, la pasa a los nuevos
	static juce::String carpetaGuardada(juce::PropertiesFile& _nuevo, juce::PropertiesFile& _viejo);

private:
	struct Sinte
	{
		std::shared_ptr<jd800::Motor> motor;
		synthLib::BoardThread<jd800::Motor> hilo;
		explicit Sinte(std::shared_ptr<jd800::Motor> _m) : motor(std::move(_m)), hilo(*motor, "JD800") {}
	};

	void run() override;
	void timerCallback() override { sincronizar(); }
	void entregar(jd800::Motor& _m);
	void armar();

	mutable std::mutex m_mutex;			// lo de acá abajo; el hilo del DAW sólo lo intenta
	std::shared_ptr<Sinte> m_sinte;
	std::vector<uint8_t> m_estado;		// el último que se pidió o se guardó
	juce::File m_carpeta;
	juce::String m_aviso;
	bool m_pedido = false;

	std::vector<Deslizador*> m_deslizadores;	// son del AudioProcessor
	std::array<std::atomic<int>, 64> m_pedidos;	// posición que falta pasarle al sinte, o -1
	std::atomic<bool> m_armando{false}, m_callar{false};
	std::atomic<juce::uint32> m_ultimoBloque{0};
	std::atomic<uint8_t> m_color{0};

	// Sólo el hilo del DAW
	double m_frecuencia = 44100;
	juce::AudioBuffer<float> m_cola;	// a 44100, lo que falta convertir
	int m_enCola = 0;
	juce::WindowedSincInterpolator m_conversor[2];
	std::vector<synthLib::SMidiEvent> m_entra, m_sale;
	std::bitset<128> m_apretadas[16];	// para soltarlas cuando el DAW pide silencio
	std::bitset<16> m_pedales;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Procesador)
};
