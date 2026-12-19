#include "ventana.h"

#include "synthLib/lcdfonts.h"

#include "fuentes.h"

#include <tuple>

using jd800::panel::Luces;

namespace
{
	// Los colores salen de fotos del 800: chapa gris oscura, canaletas y teclas negras, letras claras, luces rojas
	const juce::Colour Chapa(0xff6f6c6f), Chapa2(0xff514e51), Costado(0xff4a494d), Costado2(0xff363539), Banda(0xff3a393d), Banda2(0xff29282b);
	const juce::Colour Placa(0xff1c1c1f), Canal(0xff0c0c0e), Borde(0xff0a0a0b), Tecla(0xff3b3d42), Tecla2(0xff232428);
	const juce::Colour Texto(0xfff1f1f2), Tenue(0xffb9babf), Naranja(0xffffb35c);
	const juce::Colour LuzPrendida(0xffff3b22), LuzApagada(0xff40150f);
	constexpr int Paso = 27, AltoSlider = 116;

	// Los dos cortes inclinados de la izquierda. Entre ellos van los tones, y los botones giran con el corte,
	// como en el 800.
	constexpr float CorteArriba = 96, CortePendiente = 62.0f / float(Panel::BandaY);
	constexpr int AnchoTones = 90;
	float corte(const float _y) { return CorteArriba + _y * CortePendiente; }
	juce::AffineTransform inclinacion(const int _franja)
	{
		return juce::AffineTransform::rotation(-std::atan(CortePendiente), 96, 8).translated(-3.4f + float((_franja - 1) * AnchoTones), 0);
	}

	// Números de los botones: docs/panel.md
	constexpr uint8_t Bancos[] = {0x0E, 0x0B, 0x23, 0x0A, 0x09, 0x21, 0x08, 0x0C};
	constexpr uint8_t Patches[] = {0x26, 0x3E, 0x3B, 0x22, 0x3A, 0x39, 0x20, 0x38};

	bool prendida(const Luces& _l, const int _cual)
	{
		const auto v = _l[size_t(_cual)];
		return v == jd800::panel::Luz::Prendida || (v == jd800::panel::Luz::Titila && juce::Time::getMillisecondCounter() / 250 % 2 == 0);
	}

	juce::Font fuente(const Letra _l, const float _alto)
	{
		const juce::SharedResourcePointer<Fuentes> f;
		return juce::Font(f->tipos[size_t(_l)]).withHeight(_alto);
	}

	void pintarLuz(juce::Graphics& _g, const juce::Rectangle<float> _r, const bool _prendida)
	{
		const auto c = _r.getCentre();
		if(_prendida)
		{
			const auto halo = _r.expanded(4);
			_g.setGradientFill({LuzPrendida.withAlpha(0.55f), c.x, c.y, LuzPrendida.withAlpha(0.0f), c.x, halo.getBottom(), true});
			_g.fillEllipse(halo);
		}
		_g.setColour(Borde);
		_g.fillEllipse(_r.expanded(0.8f));
		_g.setGradientFill({_prendida ? juce::Colour(0xffffb3a0) : juce::Colour(0xff743026), c.x - 1, c.y - 1, _prendida ? LuzPrendida : LuzApagada, c.x, _r.getBottom(), true});
		_g.fillEllipse(_r);
	}

	// Una tecla de plástico negro, de la forma que sea: sombra, cara con luz arriba y filo claro
	void pintarTecla(juce::Graphics& _g, const juce::Path& _forma, const bool _encima, const bool _abajo)
	{
		const auto r = _forma.getBounds();
		const auto baja = juce::AffineTransform::translation(0, _abajo ? 1.0f : 0.0f);
		_g.setColour(juce::Colours::black.withAlpha(0.45f));
		_g.fillPath(_forma, juce::AffineTransform::translation(0, _abajo ? 1.0f : 2.0f));
		const auto arriba = _abajo ? Tecla2 : _encima ? Tecla.brighter(0.25f) : Tecla;
		const auto abajo = _abajo ? Tecla2.brighter(0.08f) : _encima ? Tecla2.brighter(0.2f) : Tecla2;
		_g.setGradientFill({arriba, 0, r.getY(), abajo, 0, r.getBottom(), false});
		_g.fillPath(_forma, baja);
		if(!_abajo)		// la luz que pega en el borde de arriba
		{
			const juce::Graphics::ScopedSaveState guarda(_g);
			_g.reduceClipRegion(_forma);
			_g.setGradientFill({juce::Colours::white.withAlpha(0.32f), 0, r.getY(), juce::Colours::white.withAlpha(0.0f), 0, r.getY() + r.getHeight() * 0.5f, false});
			_g.strokePath(_forma, juce::PathStrokeType(3.2f));
		}
		_g.setColour(Borde);
		_g.strokePath(_forma, juce::PathStrokeType(1.1f), baja);
	}

	juce::Path redondeado(const juce::Rectangle<float> _r, const float _radio)
	{
		juce::Path p;
		p.addRoundedRectangle(_r, _radio);
		return p;
	}

	void pintarPerilla(juce::Graphics& _g, const juce::Rectangle<float> _r, const float _angulo)
	{
		const auto c = _r.getCentre();
		_g.setColour(juce::Colours::black.withAlpha(0.4f));
		_g.fillEllipse(_r.translated(0, 2.5f));
		_g.setColour(Borde);
		_g.fillEllipse(_r);
		// el borde estriado
		_g.setColour(juce::Colour(0xff55575d));
		for(int i = 0; i < 30; ++i)
		{
			const float a = _angulo + float(i) * juce::MathConstants<float>::twoPi / 30;
			_g.drawLine({c.getPointOnCircumference(_r.getWidth() / 2 - 3.6f, a), c.getPointOnCircumference(_r.getWidth() / 2 - 0.8f, a)}, 1.1f);
		}
		const auto cara = _r.reduced(3.6f);
		_g.setGradientFill({juce::Colour(0xff55575d), c.x, cara.getY(), juce::Colour(0xff1f2024), c.x, cara.getBottom(), false});
		_g.fillEllipse(cara);
		_g.setGradientFill({juce::Colour(0xff2a2b30), c.x, cara.getY(), juce::Colour(0xff3d3f45), c.x, cara.getBottom(), false});
		_g.fillEllipse(cara.reduced(1.6f));
		_g.setColour(Texto);
		_g.drawLine({c.getPointOnCircumference(_r.getWidth() * 0.12f, _angulo), c.getPointOnCircumference(_r.getWidth() / 2 - 4.2f, _angulo)}, 2.2f);
	}
}

Fuentes::Fuentes() : tipos{
	juce::Typeface::createSystemTypefaceFor(fuentes::BarlowCondensed600_ttf, size_t(fuentes::BarlowCondensed600_ttfSize)),
	juce::Typeface::createSystemTypefaceFor(fuentes::BarlowCondensed700_ttf, size_t(fuentes::BarlowCondensed700_ttfSize)),
	juce::Typeface::createSystemTypefaceFor(fuentes::Barlow500_ttf, size_t(fuentes::Barlow500_ttfSize)),
	juce::Typeface::createSystemTypefaceFor(fuentes::BarlowItalic500_ttf, size_t(fuentes::BarlowItalic500_ttfSize))}
{
}

// ---- Pantallas ------------------------------------------------------------

void Panel::Pantallas::mostrar(const jd800::Placa::Vidrio& _v)
{
	if(_v.letras == m_vidrio.letras && _v.propios == m_vidrio.propios && _v.cursor == m_vidrio.cursor)
		return;
	m_vidrio = _v;
	repaint();
}

juce::Colour Panel::Pantallas::fondo(const ColorLcd _c)
{
	return _c == ColorLcd::Verde ? juce::Colour(0xff91d743) : _c == ColorLcd::Azul ? juce::Colour(0xff1a5dd0) : juce::Colour(0xffff9420);
}

juce::Colour Panel::Pantallas::letra(const ColorLcd _c)
{
	return _c == ColorLcd::Verde ? juce::Colour(0xff122000) : _c == ColorLcd::Azul ? juce::Colour(0xffeaf4ff) : juce::Colour(0xff2a1500);
}

void Panel::Pantallas::mouseUp(const juce::MouseEvent& _e)
{
	if(_e.mods.isLeftButtonDown() && getLocalBounds().contains(_e.getPosition()) && alTocar)
		alTocar();
}

void Panel::Pantallas::colores(const ColorLcd _c)
{
	if(std::exchange(m_color, _c) != _c)
		repaint();
}

void Panel::Pantallas::paint(juce::Graphics& _g)
{
	const auto Vidrio = fondo(m_color), Prendido = letra(m_color), Apagado = Vidrio.interpolatedWith(Prendido, 0.07f);
	// Un solo controlador, dos vidrios: columnas 0 a 21 y 24 a 39. Cada letra son 5 x 8 puntos.
	constexpr int Separacion = 12, Relleno = 10;
	const float punto = float(getWidth() - Separacion - 4 * Relleno) / float((22 + 16) * 6);
	const float alto = punto * 1.25f;
	float x0 = 0;
	for(const auto [desde, letras] : {std::pair{0, 22}, {24, 16}})
	{
		const float ancho = float(letras * 6) * punto + 2 * Relleno;
		const juce::Rectangle<float> r(x0, 0, ancho, float(getHeight()));
		_g.setColour(Borde);
		_g.fillRoundedRectangle(r, 3);
		// la luz de atrás es más fuerte en el medio
		_g.setGradientFill({Vidrio.brighter(0.1f), r.getCentreX(), r.getCentreY(), Vidrio.darker(0.18f), r.getX(), r.getCentreY(), true});
		_g.fillRect(r.reduced(2));
		const float y0 = (float(getHeight()) - alto * 18) / 2;
		for(int linea = 0; linea < 2; ++linea)
			for(int c = 0; c < letras; ++c)
			{
				const int celda = linea * 40 + desde + c;
				const auto letra = m_vidrio.letras[size_t(celda)];
				const auto* dibujo = letra < 16 ? &m_vidrio.propios[size_t(letra & 7) * 8] : synthLib::getCharacterData(letra);
				for(int f = 0; f < 8; ++f)
				{
					const int bits = dibujo[f] | (celda == m_vidrio.cursor && f == 7 ? 0x1F : 0);
					for(int p = 0; p < 5; ++p)
					{
						_g.setColour(bits & (0x10 >> p) ? Prendido : Apagado);
						_g.fillRect(x0 + Relleno + float(c * 6 + p) * punto, y0 + float(linea * 10 + f) * alto, punto * 0.88f, alto * 0.88f);
					}
				}
			}
		// sombra del marco sobre el vidrio y un reflejo muy leve
		const auto v = r.reduced(2);
		_g.setGradientFill({juce::Colours::black.withAlpha(0.35f), 0, v.getY(), juce::Colours::transparentBlack, 0, v.getY() + 7, false});
		_g.fillRect(v.withHeight(7));
		juce::Path brillo;
		brillo.addQuadrilateral(v.getX() + v.getWidth() * 0.62f, v.getY(), v.getX() + v.getWidth() * 0.8f, v.getY(), v.getX() + v.getWidth() * 0.7f, v.getBottom(), v.getX() + v.getWidth() * 0.52f, v.getBottom());
		_g.setColour(juce::Colours::white.withAlpha(0.06f));
		_g.fillPath(brillo);
		x0 += ancho + Separacion;
	}
}

void Panel::Digitos::mostrar(const uint16_t _segmentos)
{
	if(std::exchange(m_segmentos, _segmentos) != _segmentos)
		repaint();
}

void Panel::Digitos::paint(juce::Graphics& _g)
{
	_g.setColour(Borde);
	_g.fillRoundedRectangle(getLocalBounds().toFloat(), 3);
	_g.setGradientFill({juce::Colour(0xff220b09), 0, 0, juce::Colour(0xff140706), 0, float(getHeight()), false});
	_g.fillRect(getLocalBounds().reduced(2));
	const float g = 4, a = 17, h = (float(getHeight()) - 24) / 2, y = 12;
	for(int d = 0; d < 2; ++d)
	{
		const float x = 10 + float(d) * 27;
		// a, b, c, d, e, f, g, punto
		const juce::Rectangle<float> s[8] = {
			{x, y - g / 2, a, g}, {x + a - g / 2, y, g, h}, {x + a - g / 2, y + h, g, h}, {x, y + 2 * h - g / 2, a, g},
			{x - g / 2, y + h, g, h}, {x - g / 2, y, g, h}, {x, y + h - g / 2, a, g}, {x + a + 3, y + 2 * h - g / 2, g, g}};
		for(int i = 0; i < 8; ++i)
		{
			const bool p = m_segmentos >> (d * 8 + i) & 1;
			if(p)
				for(const float e : {3.0f, 1.5f})
				{
					_g.setColour(LuzPrendida.withAlpha(0.14f));
					_g.fillRoundedRectangle(s[i].expanded(e), 3);
				}
			_g.setColour(p ? juce::Colour(0xffff4a2e) : juce::Colour(0xff34110d));
			_g.fillRoundedRectangle(s[i].reduced(0.5f), 1.5f);
		}
	}
}

// ---- Botones --------------------------------------------------------------

Panel::Boton::Boton(const juce::String& _texto, const uint8_t _numero, const int _luz, Procesador& _p)
	: TextButton(_texto), luz(_luz), m_p(_p), m_numero(_numero)
{
}

Panel::Boton::~Boton()
{
	if(m_apretado && !alApretar)
		if(const auto m = m_p.motor())
			m->boton(m_numero, false);
}

void Panel::Boton::paintButton(juce::Graphics& _g, const bool _encima, const bool _abajo)
{
	auto r = getLocalBounds().toFloat();
	if(forma != Forma::Tecla)
	{
		// Como las del 800: triángulos con las puntas apenas redondeadas
		r = r.reduced(2, 2).withTrimmedBottom(1);
		juce::Path t;
		switch(forma)
		{
		case Forma::Arriba: t.addTriangle(r.getX(), r.getBottom(), r.getCentreX(), r.getY(), r.getRight(), r.getBottom()); break;
		case Forma::Abajo: t.addTriangle(r.getX(), r.getY(), r.getRight(), r.getY(), r.getCentreX(), r.getBottom()); break;
		case Forma::Izquierda: t.addTriangle(r.getRight(), r.getY(), r.getRight(), r.getBottom(), r.getX(), r.getCentreY()); break;
		default: t.addTriangle(r.getX(), r.getY(), r.getRight(), r.getCentreY(), r.getX(), r.getBottom()); break;
		}
		pintarTecla(_g, t.createPathWithRoundedCorners(3.5f), _encima, _abajo);
		return;
	}
	if(rotulada && getButtonText().isNotEmpty())
	{
		_g.setColour(Texto);
		_g.setFont(fuente(Letra::Rotulo, 10.5f));
		_g.drawFittedText(getButtonText().toUpperCase(), r.removeFromTop(11).toNearestInt(), juce::Justification::centred, 1, 0.7f);
		r.removeFromTop(1);
		r = r.withSizeKeepingCentre(std::min(r.getWidth() - 4, 46.0f), r.getHeight());
	}
	r = r.reduced(1).withTrimmedBottom(1);
	pintarTecla(_g, redondeado(r, 2.5f), _encima, _abajo);
	if(luz >= 0)
		pintarLuz(_g, r.withSizeKeepingCentre(6, 6).translated(0, _abajo ? 1.0f : 0.0f), m_prendida);
}

void Panel::Boton::iluminar(const bool _prendida)
{
	if(std::exchange(m_prendida, _prendida) != _prendida)
		repaint();
}

// Si el clic fue tan rápido que no se llegó a dibujar, JUCE vuelve a hundir el botón 100 ms para que
// se vea. Eso es sólo dibujo: para el 800 sería apretarlo dos veces.
void Panel::Boton::mouseUp(const juce::MouseEvent& _e)
{
	m_soltando = true;
	TextButton::mouseUp(_e);
	m_soltando = false;
}

void Panel::Boton::buttonStateChanged()
{
	if(isDown() == m_apretado || (m_soltando && isDown()))
		return;
	m_apretado = isDown();
	if(alApretar)
	{
		if(m_apretado)
			alApretar();
	}
	else if(const auto m = m_p.motor())
		m->boton(m_numero, m_apretado);
	if(!m_apretado)		// puede haber cambiado el patch: que el DAW ofrezca guardar
		m_p.updateHostDisplay(juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
}

// ---- Sliders y perillas ---------------------------------------------------

Panel::Control::Control(Procesador& _p, const uint8_t _numero, const juce::String& _texto, const bool _perilla)
	: numero(_numero), m_p(_p), m_parametro(_p.deslizador(_numero)), m_texto(_texto), m_perilla(_perilla)
{
	setTitle(m_parametro ? m_parametro->getName(64) : _texto);
	if(m_parametro)
		setTooltip(getTitle());
}

void Panel::Control::paint(juce::Graphics& _g)
{
	// El rótulo arriba y la canaleta abajo, como en el 800
	auto r = getLocalBounds();
	const auto rotulo = r.removeFromTop(m_perilla ? 12 : 20);
	_g.setColour(Texto);
	_g.setFont(fuente(Letra::Rotulo, 10.0f));
	_g.drawFittedText(m_texto.toUpperCase(), rotulo, m_perilla ? juce::Justification::centred : juce::Justification::centredBottom, 2, 0.8f);
	const float v = float(m_posicion) / 127.0f;
	if(m_perilla)
	{
		pintarPerilla(_g, r.toFloat().withSizeKeepingCentre(34, 34).translated(0, -1), juce::MathConstants<float>::pi * (v * 1.5f - 0.75f));
		return;
	}
	const auto canal = juce::Rectangle<float>(3, float(r.getY()) + 2, 18, float(r.getHeight()) - 4);
	const float arriba = canal.getY() + 8, recorrido = canal.getHeight() - 16;
	_g.setColour(juce::Colours::white.withAlpha(0.16f));	// el filo de la chapa, que agarra luz abajo
	_g.fillRoundedRectangle(canal.expanded(1).translated(0, 1), 2);
	_g.setColour(Canal);
	_g.fillRoundedRectangle(canal, 1.5f);
	_g.setColour(juce::Colour(0xff232327));
	_g.fillRect(canal.withSizeKeepingCentre(3, canal.getHeight() - 8));
	_g.setColour(Tenue.withAlpha(0.75f));
	for(int i = 0; i <= 10; ++i)
		_g.fillRect(canal.getRight() + 1.5f, arriba + recorrido * float(i) / 10 - 0.5f, i % 5 ? 2.0f : 4.0f, 1.0f);
	const auto tapa = juce::Rectangle<float>(canal.getX() + 1, arriba + recorrido * (1 - v) - 7.5f, 16, 15);
	_g.setColour(juce::Colours::black.withAlpha(0.6f));
	_g.fillRoundedRectangle(tapa.translated(0, 2), 1.5f);
	const float claro = m_agarrado ? 0.3f : 0.0f;
	// dos caras, con la raya en el filo
	_g.setGradientFill({juce::Colour(0xff6a6c72).brighter(claro), 0, tapa.getY(), juce::Colour(0xff3c3d42).brighter(claro), 0, tapa.getCentreY(), false});
	_g.fillRoundedRectangle(tapa, 1.5f);
	_g.setGradientFill({juce::Colour(0xff4c4e54).brighter(claro), 0, tapa.getCentreY(), juce::Colour(0xff242529).brighter(claro), 0, tapa.getBottom(), false});
	_g.fillRect(tapa.withTrimmedTop(7.5f).withTrimmedBottom(1));
	_g.setColour(Texto);
	_g.fillRect(tapa.withSizeKeepingCentre(tapa.getWidth(), 1.8f));
}

void Panel::Control::mover(const int _posicion)
{
	const int p = juce::jlimit(0, 127, _posicion);
	if(p == m_posicion)
		return;
	m_posicion = p;
	m_movido = juce::Time::getMillisecondCounter();
	if(m_parametro)
		m_parametro->setValueNotifyingHost(float(p) / 127.0f);
	else
		m_p.mover(numero, p);
	repaint();
}

void Panel::Control::mouseDown(const juce::MouseEvent&)
{
	m_agarrado = true;
	m_inicio = m_posicion;
	if(m_parametro)
		m_parametro->beginChangeGesture();
	repaint();
}

void Panel::Control::mouseDrag(const juce::MouseEvent& _e)
{
	const float largo = (m_perilla ? 160.0f : float(getHeight() - 42)) * (_e.mods.isShiftDown() ? 4.0f : 1.0f);
	mover(m_inicio - juce::roundToInt(float(_e.getDistanceFromDragStartY()) * 127.0f / largo));
}

void Panel::Control::mouseUp(const juce::MouseEvent&)
{
	m_agarrado = false;
	if(m_parametro)
		m_parametro->endChangeGesture();
	repaint();
}

void Panel::Control::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& _r)
{
	if(m_agarrado || _r.deltaY == 0)
		return;
	if(m_parametro)
		m_parametro->beginChangeGesture();
	mover(m_posicion + (_r.deltaY > 0 ? 2 : -2));
	if(m_parametro)
		m_parametro->endChangeGesture();
}

void Panel::Control::seguir(const jd800::Motor::Panel& _e)
{
	if(m_agarrado)
		return;
	int p = m_posicion;
	if(m_parametro)
		p = m_parametro->posicion();
	else if(numero != jd800::panel::DeslizadorValor && _e.palette >= 0 && juce::Time::getMillisecondCounter() - m_movido > 600)
		p = _e.posiciones[numero];
	if(std::exchange(m_posicion, p) != p)
		repaint();
}

// ---- Envolventes ----------------------------------------------------------

void Panel::Envolvente::mostrar(const jd800::Motor::Panel& _e)
{
	// Dentro del tone, en el orden de los sliders (emulador/src/panel.h)
	const auto [desde, cuantos] = m_tipo == Tipo::Pitch ? std::pair{30u, 6u} : m_tipo == Tipo::Tvf ? std::pair{47u, 8u} : std::pair{65u, 7u};
	decltype(m_valores) v{};
	for(size_t t = 0; t < 4; ++t)
		std::copy_n(_e.tones[t].begin() + ptrdiff_t(desde), cuantos, v[t].begin());
	// En la Special Part no hay tones activos, pero los sliders editan el de la tecla elegida
	const auto activos = _e.parte == jd800::Placa::ParteSpecial ? uint8_t(1u << _e.tone) : _e.activos;
	const bool hay = std::any_of(_e.tones.begin(), _e.tones.end(), [](const auto& _t) { return std::any_of(_t.begin(), _t.end(), [](const auto _b) { return _b != 0; }); });
	if(v == m_valores && activos == m_activos && _e.tone == m_tone && hay == m_hay)
		return;
	m_valores = v;
	m_activos = activos;
	m_tone = _e.tone;
	m_hay = hay;
	repaint();
}

// Cada tiempo estira su tramo: es la idea de la forma, no segundos a escala. El tramo fijo es la tecla apretada.
std::vector<juce::Point<float>> Panel::Envolvente::puntos(const unsigned _tone) const
{
	const auto& v = m_valores[_tone];
	const auto r = getLocalBounds().toFloat().reduced(3, 3);
	const bool pitch = m_tipo == Tipo::Pitch;
	const float tramo = r.getWidth() / (pitch ? 3.5f : 4.5f), sosten = tramo / 2;
	const auto ancho = [&](const unsigned _n) { return tramo * (0.04f + 0.96f * float(std::min<int>(v[_n], 100)) / 100); };
	const auto alto = [&](const int _v) { return r.getBottom() - r.getHeight() * float(std::min(_v, 100)) / 100; };
	std::vector<juce::Point<float>> p;
	float x = r.getX();
	const auto ir = [&](const float _dx, const int _nivel) { p.emplace_back(x += _dx, alto(_nivel)); };
	if(pitch)		// L0 T1 L1 T2 T3 L2. Medido: T2 vuelve a la nota, que es 50, y al soltar T3 lleva a L2
	{
		ir(0, v[0]);
		ir(ancho(1), v[2]);
		ir(ancho(3), 50);
		ir(sosten, 50);
		ir(ancho(4), v[5]);
	}
	else			// T1 L1 T2 L2 T3 Sus T4 y, en el TVF, L4
	{
		ir(0, 0);
		ir(ancho(0), v[1]);
		ir(ancho(2), v[3]);
		ir(ancho(4), v[5]);
		ir(sosten, v[5]);
		ir(ancho(6), m_tipo == Tipo::Tvf ? v[7] : 0);
	}
	return p;
}

void Panel::Envolvente::paint(juce::Graphics& _g)
{
	const auto r = getLocalBounds().toFloat().reduced(3, 3);
	const float base = m_tipo == Tipo::Pitch ? r.getCentreY() : r.getBottom();
	const float rayas[] = {2, 2};
	_g.setColour(Tenue.withAlpha(0.4f));
	_g.drawDashedLine({r.getX(), base, r.getRight(), base}, rayas, 2, 0.8f);
	if(!m_hay)
		return;
	const auto dibujar = [&](const unsigned _tone, const bool _principal)
	{
		const auto p = puntos(_tone);
		juce::Path c;
		c.startNewSubPath(p.front());
		for(const auto& q : p)
			c.lineTo(q);
		_g.setColour(_principal ? Texto : Tenue.withAlpha(0.5f));
		_g.strokePath(c, juce::PathStrokeType(_principal ? 1.5f : 1.0f));
		if(_principal)
			for(const auto& q : p)
				_g.fillEllipse(juce::Rectangle<float>(3.4f, 3.4f).withCentre(q));
	};
	for(unsigned t = 0; t < 4; ++t)
		if(m_activos >> t & 1 && t != m_tone)
			dibujar(t, false);
	dibujar(m_tone, m_activos >> m_tone & 1);
}

void Panel::Sinfin::paint(juce::Graphics& _g)
{
	pintarPerilla(_g, getLocalBounds().toFloat().withSizeKeepingCentre(38, 38).translated(0, -1), float(m_giro) * juce::MathConstants<float>::twoPi / 24);
}

void Panel::Sinfin::girar(const int _pasos)
{
	if(!_pasos)
		return;
	m_giro += _pasos;
	if(const auto m = m_p.motor())
		m->perilla(_pasos);
	m_p.updateHostDisplay(juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
	repaint();
}

void Panel::Sinfin::mouseDrag(const juce::MouseEvent& _e)
{
	const int van = (_e.getDistanceFromDragStartX() - _e.getDistanceFromDragStartY()) / 6;
	girar(van - std::exchange(m_dado, van));
}

void Panel::Sinfin::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& _r)
{
	girar(_r.deltaY > 0 ? 1 : _r.deltaY < 0 ? -1 : 0);
}

// ---- Lo que no es del 800 --------------------------------------------------

Panel::Aspecto::Aspecto()
{
	setColour(juce::TextButton::textColourOffId, Texto);
	setColour(juce::TextButton::textColourOnId, Texto);
	setColour(juce::TooltipWindow::backgroundColourId, Placa);
	setColour(juce::TooltipWindow::textColourId, Texto);
	setColour(juce::TooltipWindow::outlineColourId, Tenue.withAlpha(0.5f));
}

void Panel::Aspecto::drawButtonBackground(juce::Graphics& _g, juce::Button& _b, const juce::Colour&, const bool _encima, const bool _abajo)
{
	const bool apagado = !_b.isEnabled();
	if(apagado)
		_g.beginTransparencyLayer(0.5f);
	pintarTecla(_g, redondeado(_b.getLocalBounds().toFloat().reduced(1).withTrimmedBottom(1), 2.5f), _encima, _abajo);
	if(apagado)
		_g.endTransparencyLayer();
}

juce::Font Panel::Aspecto::getTextButtonFont(juce::TextButton&, int) { return fuente(Letra::Rotulo, 12.5f); }
juce::Font Panel::Aspecto::getLabelFont(juce::Label&) { return fuente(Letra::Normal, 12.5f); }

void Panel::Teclado::drawWhiteNote(const int _nota, juce::Graphics& _g, const juce::Rectangle<float> _r, const bool _abajo, const bool _encima, juce::Colour, juce::Colour)
{
	const juce::Colour base = _abajo ? Naranja : _encima ? juce::Colours::white : juce::Colour(0xfff3f1ea);
	_g.setGradientFill({base.darker(0.25f), 0, _r.getY(), base, 0, _r.getY() + 12, false});
	_g.fillRect(_r);
	_g.setColour(base.darker(0.18f));
	_g.fillRect(_r.withTrimmedTop(_r.getHeight() - (_abajo ? 1.5f : 4.0f)));	// el frente de la tecla
	_g.setColour(juce::Colour(0xff57565a));
	_g.fillRect(_r.withWidth(1));
	_g.setColour(juce::Colours::white.withAlpha(0.7f));
	_g.fillRect(_r.withWidth(1).translated(1, 0).withTrimmedTop(8));
	if(const auto t = getWhiteNoteText(_nota); t.isNotEmpty())
	{
		_g.setColour(juce::Colour(0xff5d5c5f));
		_g.setFont(fuente(Letra::Rotulo, 10.0f));
		_g.drawText(t, _r.withTrimmedBottom(5), juce::Justification::centredBottom, false);
	}
}

void Panel::Teclado::drawBlackNote(int, juce::Graphics& _g, const juce::Rectangle<float> _r, const bool _abajo, const bool _encima, juce::Colour)
{
	_g.setColour(juce::Colour(0xff0d0d0f));
	_g.fillRoundedRectangle(_r, 1.5f);
	const auto cara = _r.reduced(2.5f, 0).withTrimmedBottom(_abajo ? 2.5f : 6.0f);
	const juce::Colour c = _abajo ? juce::Colour(0xffc87a24) : juce::Colour(0xff2e2e33).brighter(_encima ? 0.2f : 0.0f);
	_g.setGradientFill({c.darker(0.3f), 0, cara.getY(), c.brighter(0.15f), 0, cara.getBottom(), false});
	_g.fillRoundedRectangle(cara, 1.5f);
	_g.setColour(juce::Colours::white.withAlpha(0.25f));
	_g.fillRect(cara.withTrimmedTop(cara.getHeight() - 1).reduced(1, 0));
}

// ---- Armado ---------------------------------------------------------------

void Panel::seccion(const juce::String& _titulo, const int _x, const int _y, const int _ancho)
{
	m_secciones.push_back({_titulo, {_x + m_dx, _y, _ancho, 148}});
}

Panel::Control& Panel::control(const uint8_t _numero, const juce::String& _texto, const juce::Rectangle<int> _donde, const bool _perilla)
{
	m_controles.push_back(std::make_unique<Control>(m_p, _numero, _texto, _perilla));
	addAndMakeVisible(*m_controles.back());
	m_controles.back()->setBounds(_donde.translated(m_dx, 0));
	return *m_controles.back();
}

void Panel::fila(int _x, const int _y, const Textos _sliders)
{
	for(const auto& [numero, t] : _sliders)
	{
		control(uint8_t(numero), t, {_x, _y, Paso, AltoSlider});
		_x += Paso;
	}
}

Panel::Boton& Panel::boton(const juce::String& _texto, const uint8_t _numero, const juce::Rectangle<int> _donde, const int _luz)
{
	m_botones.push_back(std::make_unique<Boton>(_texto, _numero, _luz, m_p));
	auto& b = *m_botones.back();
	b.setWantsKeyboardFocus(false);
	b.setBounds(_donde.translated(m_dx, 0));
	addAndMakeVisible(b);
	return b;
}

// Una columna de luces con su botón abajo
void Panel::grupo(const juce::String& _titulo, const uint8_t _boton, const int _x, const int _y, const Textos _luces)
{
	texto(_titulo, {_x, _y, 40, 12}, _titulo == "LFO sel");
	int y = _y + 14;
	for(const auto& [luz, t] : _luces)
	{
		m_luces.push_back({luz, {_x + m_dx, y, 40, 14}, t});
		y += 15;
	}
	boton({}, _boton, {_x + 6, y + 1, 26, 15}).setTitle(_titulo);
}

Panel::Panel(Procesador& _p) : m_p(_p), m_ondas(_p), m_teclado(_p.teclado, juce::MidiKeyboardComponent::horizontalKeyboard)
{
	setLookAndFeel(&m_aspecto);

	// Los grupos de la chapa y su orden son los del panel del 800 (service notes, página 1), corridos por las franjas
	m_dx = Franja;
	constexpr int Y1 = 10, Y2 = 166, S1 = Y1 + 26, S2 = Y2 + 26, G2 = S2 - 2;
	seccion("PALETTE", 10, Y1, 122);
	fila(16, S1, {{0x10, "A"}, {0x13, "B"}, {0x12, "C"}, {0x11, "D"}});

	seccion("LFO 1", 140, Y1, 215);
	fila(144, S1, {{0x16, "Rate"}, {0x0F, "Delay"}, {0x14, "Fade"}});
	grupo("Wave", 0x2E, 230, S1 - 2, {{0x33, "TRI"}, {0x34, "SAW"}, {0x30, "SQU"}, {0x32, "S/H"}, {0x31, "RND"}});
	grupo("Offset", 0x2F, 272, S1 - 2, {{0x1C, "+"}, {0x1B, "0"}, {0x18, "-"}});
	grupo("Key trig", 0x37, 313, S1 - 2, {{0x1F, "ON"}});
	seccion("LFO 2", 140, Y2, 215);
	fila(144, S2, {{0x15, "Rate"}, {0x22, "Delay"}, {0x21, "Fade"}});
	grupo("Wave", 0x32, 230, G2, {{0x15, "TRI"}, {0x10, "SAW"}, {0x14, "SQU"}, {0x11, "S/H"}, {0x12, "RND"}});
	grupo("Offset", 0x36, 272, G2, {{0x19, "+"}, {0x1A, "0"}, {0x1D, "-"}});
	grupo("Key trig", 0x33, 313, G2, {{0x1E, "ON"}});

	seccion("PITCH ENV", 363, Y1, 264);
	fila(367, S1, {{0x03, "Velo"}, {0x05, "Time velo"}, {0x06, "Time KF"}});
	fila(458, S1, {{0x04, "L0"}, {0x2D, "T1"}, {0x2B, "L1"}, {0x29, "T2"}, {0x28, "T3"}, {0x2A, "L2"}});
	seccion("TVF ENV", 635, Y1, 318);
	fila(639, S1, {{0x1C, "Velo"}, {0x19, "Time velo"}, {0x1B, "Time KF"}});
	fila(730, S1, {{0x17, "T1"}, {0x1D, "L1"}, {0x1E, "T2"}, {0x1A, "L2"}, {0x18, "T3"}, {0x30, "Sus L"}, {0x32, "T4"}, {0x31, "L4"}});
	seccion("TVA ENV", 961, Y1, 281);
	fila(965, S1, {{0x33, "Velo"}, {0x2F, "Time velo"}, {0x3A, "Time KF"}});
	fila(1056, S1, {{0x38, "T1"}, {0x3E, "L1"}, {0x3C, "T2"}, {0x39, "L2"}, {0x3B, "T3"}, {0x37, "Sus L"}, {0x3D, "T4"}});

	for(const auto& [tipo, x, ancho] : {std::tuple{Envolvente::Tipo::Pitch, 363, 264}, {Envolvente::Tipo::Tvf, 635, 318}, {Envolvente::Tipo::Tva, 961, 281}})
	{
		m_envolventes.push_back(std::make_unique<Envolvente>(tipo));
		addAndMakeVisible(*m_envolventes.back());
		m_envolventes.back()->setBounds(x + 78 + m_dx, Y1 + 1, ancho - 84, 25);
	}

	seccion("COMMON", 10, Y2, 122);
	grupo("Hold", 0x35, 24, G2, {{0x17, "ON"}});
	grupo("Velo crv", 0x34, 76, G2, {{0x0D, "1"}, {0x0C, "2"}, {0x0E, "3"}, {0x0F, "4"}});
	seccion("WG", 363, Y2, 327);
	control(0x25, "Coarse", {366, S2 + 4, 50, 52}, true);
	control(0x24, "Fine", {366, S2 + 62, 50, 52}, true);
	fila(418, S2, {{0x1F, "Rnd"}, {0x26, "Key F"}});
	texto("Waveform", {476, G2, 50, 12});
	addAndMakeVisible(m_ondas);
	m_ondas.setBounds(479 + m_dx, S2 + 12, 44, 44);
	m_ondas.setTitle("WG Waveform");
	m_ondas.setTooltip("WG Waveform");
	grupo("Bender", 0x16, 528, G2, {{0x07, "ON"}});
	grupo("A-t bend", 0x31, 528, S2 + 56, {{0x13, "ON"}});
	fila(576, S2, {{0x2E, "Lever"}, {0x23, "A-touch"}, {0x20, "LFO1"}, {0x2C, "LFO2"}});
	seccion("TVF", 698, Y2, 255);
	grupo("Mode", 0x1A, 702, G2, {{0x3A, "HPF"}, {0x39, "BPF"}, {0x38, "LPF"}});
	fila(744, S2, {{0x08, "Cutoff"}, {0x0A, "Reso"}, {0x0C, "Key F"}, {0x0B, "A-touch"}});
	grupo("LFO sel", 0x1B, 854, G2, {{0x3B, "LFO1"}, {0x3C, "LFO2"}});
	fila(896, S2, {{0x09, "LFO"}, {0x0E, "Env"}});
	seccion("TVA", 961, Y2, 262);
	fila(969, S2, {{0x0D, "Bias pnt"}});
	grupo("Bias dir", 0x1C, 1002, G2, {{0x3E, "UP"}, {0x3D, "LOW"}});
	fila(1050, S2, {{0x36, "Bias lev"}, {0x07, "Level"}, {0x34, "A-touch"}});
	grupo("LFO sel", 0x1D, 1140, G2, {{0x3F, "LFO1"}, {0x37, "LFO2"}});
	fila(1188, S2, {{0x35, "LFO"}});

	m_dx = 0;

	// El costado izquierdo: los menús, en bloques
	int y = 8;
	for(const auto& [titulo, botones] : {
		std::pair<const char*, std::vector<std::pair<const char*, int>>>{"EDIT", {{"Patch common", 0x11}, {"Patch effect", 0x10}, {"Effects", 0x03}}},
		{"UTILITY", {{"Copy", 0x0D}, {"Write", 0x3C}, {"Compare", 0x24}}},
		{"MODE", {{"Single", 0x2D}, {"Multi", 0x2C}, {"Tune / Func", 0x15}, {"MIDI", 0x05}, {"Data transfer", 0x3D}, {"Exit", 0x18}}}})
	{
		texto(titulo, {6, y, 90, 11});
		m_textos.back().franja = 1;
		y += 13;
		for(size_t k = 0; k < botones.size(); ++k)
			boton(botones[k].first, uint8_t(botones[k].second), {6 + int(k % 2) * 46, y + int(k / 2) * 34, 44, 32}).setTransform(inclinacion(1));
		y += int(botones.size() + 1) / 2 * 34 + 6;
	}

	// Los tones, en la otra franja. En el 800 hay un solo juego de botones y LAYER/ACTIVE cambia para qué
	// sirve; acá están los dos a la vez, y el motor aprieta LAYER/ACTIVE cuando hace falta.
	y = 8;
	for(const bool activo : {false, true})
	{
		texto(activo ? "ACTIVE" : "LAYER", {19, y, 75, 11});
		m_textos.back().franja = 2;
		y += 13;
		for(int t = 0; t < 4; ++t)
		{
			const auto letra = juce::String::charToString(juce::juce_wchar('A' + t));
			auto& b = boton(letra, jd800::panel::BotonesTone[size_t(t)], {19 + t % 2 * 39, y + t / 2 * 36, 36, 34}, 0);
			b.setTransform(inclinacion(2));
			b.setTitle((activo ? "Active " : "Layer ") + letra);
			b.setTooltip((activo ? juce::String::fromUTF8("Prendido: los sliders editan el tone ") : juce::String("Prendido: suena el tone ")) + letra);
			b.alApretar = [this, activo, t]
			{
				if(const auto m = m_p.motor())
					m->tone(activo, unsigned(t));
			};
			(activo ? m_activos : m_capas)[size_t(t)] = &b;
		}
		y += 2 * 36 + 12;
	}
	boton("Manual", 0x25, {19, y, 75, 34}).setTransform(inclinacion(2));

	addAndMakeVisible(m_carpeta);
	m_carpeta.setBounds(14, 396, 62, 22);
	m_carpeta.onClick = [this] { pedirCarpeta(); };

	// La banda de abajo: SOLO y compañía, Multi, VALUE, display, pantallas, cursores y bancos
	constexpr int Y3 = 326;
	boton("Solo", 0x01, {192, Y3 + 18, 72, 38}, 0x01);
	boton("Porta", 0x00, {276, Y3 + 18, 72, 38}, 0x00).setTitle("Portamento");
	boton("Key transp", 0x02, {360, Y3 + 18, 72, 38}, 0x02);
	control(jd800::panel::DeslizadorValor, "Value", {450, Y3 - 4, Paso, 120});
	const auto flecha = [this](const char* _texto, const uint8_t _numero, const juce::Rectangle<int> _donde, const Forma _forma, const char* _titulo)
	{
		auto& b = boton(_texto, _numero, _donde);
		b.forma = _forma;
		b.setTitle(_titulo);
	};
	texto("+ / YES", {484, Y3 + 4, 52, 11});
	flecha("+ / Yes", 0x19, {484, Y3 + 16, 52, 31}, Forma::Arriba, "+ / Yes");
	flecha("- / No", 0x30, {484, Y3 + 53, 52, 31}, Forma::Abajo, "- / No");
	texto("- / NO", {484, Y3 + 86, 52, 11});

	addAndMakeVisible(m_digitos);
	m_digitos.setBounds(556, Y3 + 6, 68, 70);
	addAndMakeVisible(m_pantallas);
	m_pantallas.setBounds(638, Y3 + 6, 640, 70);
	m_pantallas.setTitle(juce::String::fromUTF8("Color de las pantallas"));
	m_pantallas.setTooltip(juce::String::fromUTF8("Clic para cambiar el color: naranja, verde o azul"));
	m_pantallas.setMouseCursor(juce::MouseCursor::PointingHandCursor);
	m_pantallas.alTocar = [this]
	{
		m_p.setColorLcd(siguiente(m_p.colorLcd()));
		m_p.updateHostDisplay(juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
		ponerColor();
	};

	// Los cursores, en rombo
	flecha("Page +", 0x1E, {1349, Y3 + 33, 54, 30}, Forma::Arriba, "Page +");
	flecha("<", 0x0F, {1308, Y3 + 53, 34, 54}, Forma::Izquierda, "Cursor izquierda");
	flecha(">", 0x27, {1410, Y3 + 53, 34, 54}, Forma::Derecha, "Cursor derecha");
	flecha("Page -", 0x1F, {1349, Y3 + 97, 54, 30}, Forma::Abajo, "Page -");
	texto("PAGE +", {1346, Y3 + 63, 60, 11});
	texto("CURSOR", {1346, Y3 + 74, 60, 11});
	texto("PAGE -", {1346, Y3 + 85, 60, 11});

	// Los números van entre las dos filas, y valen para las dos
	constexpr int Y4 = 424;
	texto("BANK", {572, Y4, 50, 24});
	texto("NUMBER", {572, Y4 + 35, 50, 24});
	for(int i = 0; i < 8; ++i)
	{
		const juce::String n(i + 1);
		for(const bool banco : {true, false})
		{
			auto& b = boton(n, banco ? Bancos[i] : Patches[i], {638 + i * 81, banco ? Y4 : Y4 + 35, 73, 24});
			b.rotulada = false;
			b.setTitle((banco ? "Banco " : "Patch ") + n);
		}
		texto(n, {638 + i * 81, Y4 + 24, 73, 11});
	}

	// Modo Multi: la parte que se toca y se edita, y cómo se reparte lo que llega por MIDI
	constexpr int X4 = 198, Y5 = 396;
	texto("MULTI", {X4 - 6, Y5, 240, 11});
	texto("PART", {X4, Y5 + 17, 74, 11});
	flecha("Part <", 0x14, {X4 + 1, Y5 + 27, 34, 26}, Forma::Izquierda, "Parte anterior");
	flecha("Part >", 0x04, {X4 + 39, Y5 + 27, 34, 26}, Forma::Derecha, "Parte siguiente");
	boton("Part edit", 0x06, {X4 + 84, Y5 + 17, 66, 36});
	boton("Special setup", 0x13, {X4 + 158, Y5 + 17, 76, 36});
	texto("MIDI IN", {X4, Y5 + 62, 44, 22});
	addAndMakeVisible(m_reparto);
	m_reparto.setTitle("Reparto MIDI");
	m_reparto.setTooltip(juce::String::fromUTF8("En Multi. Parte elegida: todo lo que llega toca esa parte, sin importar el canal. Por canales: cada canal MIDI toca su parte."));
	m_reparto.setWantsKeyboardFocus(false);
	m_reparto.setBounds(X4 + 48, Y5 + 62, 186, 22);
	m_reparto.onClick = [this]
	{
		if(const auto m = m_p.motor())
		{
			m->ponerPorCanales(!m->porCanales());
			m_p.updateHostDisplay(juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
		}
	};

	addAndMakeVisible(m_teclado);
	m_teclado.setAvailableRange(24, 108);
	m_teclado.setWantsKeyboardFocus(false);
	m_teclado.setBounds(10, TecladoY, Ancho - 20, 74);
	m_teclado.setKeyWidth(float(Ancho - 20) / 50.0f);	// blancas entre Do1 y Do8
	addAndMakeVisible(m_aviso);
	m_aviso.setBounds(6, 568, Ancho - 12, 22);
	m_aviso.setMinimumHorizontalScale(0.7f);

	ponerColor();
	setSize(Ancho, Alto);
	startTimerHz(30);
	timerCallback();
}

Panel::~Panel()
{
	stopTimer();
	setLookAndFeel(nullptr);
}

void Panel::pedirCarpeta()
{
	m_elegir = std::make_unique<juce::FileChooser>(juce::String::fromUTF8("Carpeta con el firmware del JD-800 y las ROMs del JD-990"), m_p.carpeta());
	m_elegir->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
		[v = juce::Component::SafePointer<Panel>(this)](const juce::FileChooser& _c)
		{
			if(v != nullptr && _c.getResult().isDirectory())
				v->m_p.elegirCarpeta(_c.getResult());
		});
}

void Panel::ponerColor()
{
	m_pantallas.colores(m_p.colorLcd());
}

void Panel::timerCallback()
{
	ponerColor();	// también cambia al abrir un proyecto
	m_p.latir(33);
	const auto m = m_p.motor();
	m_pantallas.mostrar(m ? m->vidrio() : jd800::Placa::Vidrio{});
	const auto e = m ? m->estadoPanel() : jd800::Motor::Panel{};
	m_reparto.setEnabled(e.parte != 0);
	m_reparto.setButtonText(m && m->porCanales() ? "Por canales" : "Parte elegida");
	for(auto& c : m_controles)
		c->seguir(e);
	for(auto& v : m_envolventes)
		v->mostrar(e);
	for(size_t t = 0; t < 4; ++t)
	{
		m_capas[t]->iluminar(e.capas >> t & 1);
		m_activos[t]->iluminar(e.activos >> t & 1);
	}
	for(auto& b : m_botones)
		if(b->luz >= 0 && !b->alApretar)
			b->iluminar(prendida(e.luces, b->luz));
	for(auto& l : m_luces)
		if(const bool p = prendida(e.luces, l.numero); std::exchange(l.prendida, p) != p)
			repaint(l.donde.expanded(2));
	int segmentos = 0;
	for(int d = 0; d < 2; ++d)
		for(int s = 0; s < 8; ++s)
			segmentos |= prendida(e.luces, jd800::panel::Segmentos[d][s]) << (d * 8 + s);
	m_digitos.mostrar(uint16_t(segmentos));

	const auto aviso = m_p.armando() ? juce::String("Arrancando...") : m_p.aviso();
	m_aviso.setText(aviso.isNotEmpty() ? aviso : juce::String::fromUTF8("Los sliders mueven los tones activos. "
		"PALETTE mueve el último parámetro que tocaste, un tone por slider. Con Shift, más fino."), juce::dontSendNotification);
	m_aviso.setColour(juce::Label::textColourId, aviso.isNotEmpty() && !m_p.armando() ? Naranja : Tenue);
}

void Panel::paint(juce::Graphics& _g)
{
	// El fondo no cambia: se dibuja una vez, a los píxeles de la pantalla, y después se copia
	if(const float e = _g.getInternalContext().getPhysicalPixelScaleFactor(); m_fondo.isNull() || e != m_escalaFondo)
	{
		m_escalaFondo = e;
		m_fondo = juce::Image(juce::Image::RGB, int(std::ceil(float(Ancho) * e)), int(std::ceil(float(Alto) * e)), false);
		juce::Graphics g(m_fondo);
		g.addTransform(juce::AffineTransform::scale(e));
		pintarFondo(g);
	}
	_g.drawImageTransformed(m_fondo, juce::AffineTransform::scale(1 / m_escalaFondo));
	for(const auto& l : m_luces)
		pintarLuz(_g, juce::Rectangle<int>(l.donde.getX() + 4, l.donde.getY() + 4, 6, 6).toFloat(), l.prendida);
}

void Panel::pintarFondo(juce::Graphics& _g) const
{
	// Los cortes: el de los menús y el de la derecha siguen hasta el teclado; el de los tones termina en la banda
	const auto corteTones = [](const float _y) { return corte(_y) + float(AnchoTones); };
	const auto corteDer = [](const float _y) { return float(Ancho) - 1 - _y * 24 / float(BandaY); };
	const auto franja = [&](const auto& _izq, const float _y0, const float _y1)
	{
		juce::Path p;
		p.addQuadrilateral(_izq(_y0), _y0, corteDer(_y0), _y0, corteDer(_y1), _y1, _izq(_y1), _y1);
		return p;
	};
	constexpr float By = float(BandaY), Ty = float(TecladoY);
	_g.setGradientFill({Costado, 0, 0, Costado2, 0, Ty, false});
	_g.fillAll();
	_g.setGradientFill({Costado.brighter(0.09f), 0, 0, Costado2.brighter(0.09f), 0, By, false});
	_g.fillPath(franja(corte, 0, By));
	_g.setGradientFill({Chapa, 0, 0, Chapa2, 0, By, false});
	_g.fillPath(franja(corteTones, 0, By));
	_g.setGradientFill({Banda, 0, By, Banda2, 0, Ty, false});
	_g.fillPath(franja(corte, By, Ty));

	// El grano de la pintura: muy leve, siempre el mismo
	{
		juce::Image grano(juce::Image::ARGB, 256, 256, true);
		juce::Random azar(800);
		for(int y = 0; y < 256; ++y)
			for(int x = 0; x < 256; ++x)
				grano.setPixelAt(x, y, (azar.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha(azar.nextFloat() * 0.07f));
		_g.setTiledImageFill(grano, 0, 0, 1);
		_g.fillRect(0, 0, Ancho, TecladoY);
	}

	// El filo: donde la chapa dobla agarra luz, y abajo deja sombra
	_g.setGradientFill({juce::Colour(0xffd5d4d8), 0, By - 3, juce::Colour(0xff77767b), 0, By + 1, false});
	_g.fillRect(corte(By), By - 3, corteDer(By) - corte(By), 3.5f);
	_g.setGradientFill({juce::Colours::black.withAlpha(0.45f), 0, By, juce::Colours::transparentBlack, 0, By + 7, false});
	_g.fillRect(corte(By), By + 0.5f, corteDer(By) - corte(By), 7.0f);
	const auto raya = [&](const auto& _x, const float _hasta)
	{
		_g.setColour(juce::Colour(0xff151517));
		_g.drawLine(_x(0.0f), 0, _x(_hasta), _hasta, 2.4f);
		_g.setColour(juce::Colour(0xffb4b3b8));
		_g.drawLine(_x(0.0f) + 1.8f, 0, _x(_hasta) + 1.8f, _hasta, 1.0f);
	};
	raya(corte, Ty);
	raya(corteTones, By - 3);
	raya(corteDer, Ty);

	// La marca, donde el 800 tiene la suya
	_g.setColour(Texto);
	_g.setFont(fuente(Letra::Italica, 17));
	_g.drawText("Garyware", 14, 330, 120, 18, juce::Justification::left);
	_g.setFont(fuente(Letra::Titulo, 44));
	_g.drawText("GD-800", 13, 346, 130, 42, juce::Justification::left);

	// El marco único del display y las dos pantallas
	const juce::Rectangle<float> marco(544, 325, 746, 91);
	_g.setColour(juce::Colours::white.withAlpha(0.18f));
	_g.fillRoundedRectangle(marco.translated(0, 1.2f), 5);
	_g.setGradientFill({juce::Colour(0xff18191d), 0, marco.getY(), juce::Colour(0xff24252b), 0, marco.getBottom(), false});
	_g.fillRoundedRectangle(marco, 5);
	_g.setColour(Borde);
	_g.drawRoundedRectangle(marco, 5, 1.2f);
	// Los cuatro valores del segundo vidrio son los de los cuatro tones
	_g.setColour(Tenue);
	_g.setFont(fuente(Letra::Rotulo, 10));
	{
		const auto v = m_pantallas.getBounds().toFloat();
		const float punto = (v.getWidth() - 52) / 228, x = v.getX() + 22 * 6 * punto + 20 + 12 + 10;
		for(int i = 0; i < 4; ++i)
			_g.drawText(juce::String("TONE ") + "ABCD"[i], juce::Rectangle<float>(x + float(i * 24) * punto, v.getBottom(), 23 * punto, 13), juce::Justification::centred);
	}

	// El recuadro de los bancos
	_g.setColour(Placa.withAlpha(0.55f));
	_g.fillRoundedRectangle(630, 420, 656, 67, 3);

	for(const auto& [titulo, r, n, i] : m_secciones)
	{
		const bool envolvente = titulo.endsWith(" ENV"), paleta = titulo == "PALETTE";
		const auto placa = r.toFloat().withHeight(envolvente ? 47.0f : paleta ? 146.0f : 15.0f);
		_g.setColour(juce::Colours::white.withAlpha(0.14f));
		_g.fillRoundedRectangle(placa.translated(0, 1), 2);
		_g.setColour(Placa);
		_g.fillRoundedRectangle(placa, 2);
		_g.setColour(Texto);
		_g.setFont(fuente(Letra::Titulo, 13));
		_g.drawText(titulo, placa.withHeight(15).reduced(6, 0), envolvente ? juce::Justification::centredLeft : juce::Justification::centred);
	}

	for(const auto& [t, r, naranja, franjaTexto] : m_textos)
	{
		const juce::Graphics::ScopedSaveState guarda(_g);
		if(franjaTexto)
			_g.addTransform(inclinacion(franjaTexto));
		const bool titulo = t == "LAYER" || t == "ACTIVE" || t == "MULTI" || t == "EDIT" || t == "UTILITY" || t == "MODE";
		if(titulo)
		{
			_g.setColour(Placa);
			_g.fillRoundedRectangle(r.toFloat(), 1.5f);
		}
		_g.setColour(naranja ? juce::Colour(0xffffd08f) : Texto);	// más claro que Naranja, para que se lea sobre la chapa
		_g.setFont(fuente(titulo ? Letra::Titulo : Letra::Rotulo, titulo ? 11.0f : 10.5f));
		_g.drawFittedText(t.toUpperCase(), r, juce::Justification::centred, 1, 0.7f);
	}
	_g.setFont(fuente(Letra::Rotulo, 11));
	_g.setColour(Texto);
	for(const auto& l : m_luces)
		_g.drawText(l.texto, l.donde.withTrimmedLeft(15), juce::Justification::centredLeft);

	// Debajo del teclado
	_g.setColour(juce::Colour(0xff161618));
	_g.fillRect(0, TecladoY - 2, Ancho, Alto - TecladoY + 2);
}

// ---- Ventana --------------------------------------------------------------

Ventana::Ventana(Procesador& _p) : AudioProcessorEditor(_p), m_panel(_p)
{
	m_ayuda.setLookAndFeel(&m_panel.getLookAndFeel());
	addAndMakeVisible(m_panel);
	setResizable(true, true);
	getConstrainer()->setFixedAspectRatio(double(Panel::Ancho) / Panel::Alto);
	setResizeLimits(Panel::Ancho * 2 / 3, Panel::Alto * 2 / 3, Panel::Ancho * 2, Panel::Alto * 2);
	setSize(1400, juce::roundToInt(1400.0 * Panel::Alto / Panel::Ancho));	// lo de siempre, para no salirse de la pantalla
}

void Ventana::resized()
{
	m_panel.setTransform(juce::AffineTransform::scale(float(getWidth()) / float(Panel::Ancho)));
}
