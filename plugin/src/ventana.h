// La ventana: el panel del JD-800. Todo lo que se toca va al firmware como lo mandaría el panel
// de verdad, y lo que se ve (luces, display, LCD) es lo que el firmware manda.
// Licencia: GPL v3.
#pragma once

#include "procesador.h"

#include <array>

// Barlow, de Jeremy Tribby (SIL OFL 1.1, fuentes/OFL.txt). Una sola copia para todas las ventanas abiertas.
enum class Letra { Rotulo, Titulo, Normal, Italica };
struct Fuentes
{
	Fuentes();
	std::array<juce::Typeface::Ptr, 4> tipos;
};

// Dibujado siempre a un tamaño; Ventana lo escala
class Panel final : public juce::Component, juce::Timer
{
public:
	static constexpr int Ancho = 1490, Alto = 594;
	static constexpr int Franja = 230;	// las dos franjas inclinadas de la izquierda: los menús y los tones
	static constexpr int BandaY = 318;	// donde empieza la banda oscura de abajo
	static constexpr int TecladoY = 490;

	explicit Panel(Procesador& _p);
	~Panel() override;
	void paint(juce::Graphics& _g) override;
	// La curva de una envolvente, arriba de sus sliders. La clara es la del tone que muestran los sliders;
	// si hay otros activos, van atrás más apagadas.
	class Envolvente final : public juce::Component
	{
	public:
		enum class Tipo { Pitch, Tvf, Tva };
		explicit Envolvente(Tipo _t) : m_tipo(_t) { setInterceptsMouseClicks(false, false); }
		void mostrar(const jd800::Motor::Panel& _e);
		void paint(juce::Graphics& _g) override;
		std::vector<juce::Point<float>> puntos(unsigned _tone) const;	// para la prueba
	private:
		const Tipo m_tipo;
		std::array<std::array<uint8_t, 8>, 4> m_valores{};
		uint8_t m_activos = 0;
		unsigned m_tone = 0;
		bool m_hay = false;
	};

private:
	// Un clic en el vidrio cambia el color de las dos
	class Pantallas final : public juce::Component, public juce::SettableTooltipClient
	{
	public:
		std::function<void()> alTocar;
		void mouseUp(const juce::MouseEvent& _e) override;
		void mostrar(const jd800::Placa::Vidrio& _v);
		void colores(ColorLcd _c);
		void paint(juce::Graphics& _g) override;
		static juce::Colour fondo(ColorLcd _c);
		static juce::Colour letra(ColorLcd _c);
	private:
		jd800::Placa::Vidrio m_vidrio;
		ColorLcd m_color = ColorLcd::Naranja;
	};

	class Digitos final : public juce::Component
	{
	public:
		void mostrar(uint16_t _segmentos);
		void paint(juce::Graphics& _g) override;
	private:
		uint16_t m_segmentos = 0;
	};

	enum class Forma { Tecla, Arriba, Abajo, Izquierda, Derecha };

	// Avisa al apretar y al soltar, como el botón de verdad. Puede tener su luz. El rótulo va arriba
	// de la tecla, como en el 800; si es una flecha o no tiene rótulo propio, la tecla ocupa todo.
	class Boton final : public juce::TextButton
	{
	public:
		Boton(const juce::String& _texto, uint8_t _numero, int _luz, Procesador& _p);
		~Boton() override;
		void paintButton(juce::Graphics& _g, bool _encima, bool _abajo) override;
		void iluminar(bool _prendida);
		const int luz;
		Forma forma = Forma::Tecla;
		bool rotulada = true;
		std::function<void()> alApretar;	// si no es un botón del 800 tal cual
	private:
		void buttonStateChanged() override;
		void mouseUp(const juce::MouseEvent& _e) override;
		Procesador& m_p;
		uint8_t m_numero;
		bool m_apretado = false, m_soltando = false, m_prendida = false;
	};

	struct Luz { int numero; juce::Rectangle<int> donde; juce::String texto; bool prendida = false; };

	// Slider o perilla. Con parámetro, el DAW se entera; sin él (PALETTE y VALUE) va directo.
	class Control final : public juce::Component, public juce::SettableTooltipClient
	{
	public:
		Control(Procesador& _p, uint8_t _numero, const juce::String& _texto, bool _perilla);
		void paint(juce::Graphics& _g) override;
		void mouseDown(const juce::MouseEvent& _e) override;
		void mouseDrag(const juce::MouseEvent& _e) override;
		void mouseUp(const juce::MouseEvent& _e) override;
		void mouseWheelMove(const juce::MouseEvent& _e, const juce::MouseWheelDetails& _r) override;
		void seguir(const jd800::Motor::Panel& _e);
		const uint8_t numero;
	private:
		void mover(int _posicion);
		Procesador& m_p;
		Deslizador* m_parametro;
		juce::String m_texto;
		bool m_perilla, m_agarrado = false;
		int m_posicion = 0, m_inicio = 0;
		juce::uint32 m_movido = 0;
	};

	// La de las ondas gira sin fin
	class Sinfin final : public juce::Component, public juce::SettableTooltipClient
	{
	public:
		explicit Sinfin(Procesador& _p) : m_p(_p) {}
		void paint(juce::Graphics& _g) override;
		void mouseDown(const juce::MouseEvent&) override { m_dado = 0; }
		void mouseDrag(const juce::MouseEvent& _e) override;
		void mouseWheelMove(const juce::MouseEvent& _e, const juce::MouseWheelDetails& _r) override;
	private:
		void girar(int _pasos);
		Procesador& m_p;
		int m_dado = 0, m_giro = 0;
	};

	// Lo que no es del 800 (ROMs y reparto MIDI), el aviso y la ayuda
	class Aspecto final : public juce::LookAndFeel_V4
	{
	public:
		Aspecto();
		void drawButtonBackground(juce::Graphics& _g, juce::Button& _b, const juce::Colour&, bool _encima, bool _abajo) override;
		juce::Font getTextButtonFont(juce::TextButton&, int) override;
		juce::Font getLabelFont(juce::Label&) override;
	};

	class Teclado final : public juce::MidiKeyboardComponent
	{
	public:
		using MidiKeyboardComponent::MidiKeyboardComponent;
	private:
		void drawWhiteNote(int _nota, juce::Graphics& _g, juce::Rectangle<float> _r, bool _abajo, bool _encima, juce::Colour, juce::Colour) override;
		void drawBlackNote(int _nota, juce::Graphics& _g, juce::Rectangle<float> _r, bool _abajo, bool _encima, juce::Colour) override;
	};

	using Textos = std::initializer_list<std::pair<int, const char*>>;

	void timerCallback() override;
	void pedirCarpeta();
	void pintarFondo(juce::Graphics& _g) const;
	void seccion(const juce::String& _titulo, int _x, int _y, int _ancho);
	void texto(const juce::String& _t, juce::Rectangle<int> _donde, bool _naranja = false) { m_textos.push_back({_t, _donde.translated(m_dx, 0), _naranja}); }
	void ponerColor();
	Control& control(uint8_t _numero, const juce::String& _texto, juce::Rectangle<int> _donde, bool _perilla = false);
	void fila(int _x, int _y, Textos _sliders);
	Boton& boton(const juce::String& _texto, uint8_t _numero, juce::Rectangle<int> _donde, int _luz = -1);
	void grupo(const juce::String& _titulo, uint8_t _boton, int _x, int _y, Textos _luces);

	Procesador& m_p;
	juce::SharedResourcePointer<Fuentes> m_fuentes;
	Aspecto m_aspecto;
	Pantallas m_pantallas;
	Digitos m_digitos;
	Sinfin m_ondas;
	std::vector<std::unique_ptr<Boton>> m_botones;
	std::array<Boton*, 4> m_capas{}, m_activos{};
	std::vector<std::unique_ptr<Envolvente>> m_envolventes;
	std::vector<std::unique_ptr<Control>> m_controles;
	std::vector<Luz> m_luces;
	struct Rotulo { juce::String texto; juce::Rectangle<int> donde; bool naranja = false; int franja = 0; };	// franja inclinada donde va: 1 menús, 2 tones
	std::vector<Rotulo> m_secciones, m_textos;
	juce::TextButton m_carpeta{"ROMs"}, m_reparto;
	juce::Image m_fondo;	// lo que no cambia, dibujado una vez por tamaño de ventana
	float m_escalaFondo = 0;
	int m_dx = 0;		// corrimiento mientras se arma la parte de arriba
	juce::Label m_aviso;
	Teclado m_teclado;
	std::unique_ptr<juce::FileChooser> m_elegir;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Panel)
};

class Ventana final : public juce::AudioProcessorEditor
{
public:
	explicit Ventana(Procesador& _p);
	~Ventana() override { m_ayuda.setLookAndFeel(nullptr); }
	void resized() override;

private:
	Panel m_panel;
	juce::TooltipWindow m_ayuda{this, 600};

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Ventana)
};
