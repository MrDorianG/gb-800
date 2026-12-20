// Prueba lo que un DAW no ve: los ajustes, el estado y la ventana.
// Uso: prueba_ventana <carpeta con las ROMs>
// Licencia: GPL v3.
#include "../src/procesador.h"
#include "../src/ventana.h"

#include <cstdio>

static int g_fallas = 0;
static bool probar(const std::string& _n, const bool _b)
{
	printf("%s  %s\n", _b ? "bien " : "FALLA", _n.c_str());
	fflush(stdout);
	g_fallas += !_b;
	return _b;
}

static void ajustes()
{
	const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("gb800-prueba");
	dir.deleteRecursively();
	dir.createDirectory();
	{
		juce::PropertiesFile viejo(dir.getChildFile("viejo.ajustes"), {}), nuevo(dir.getChildFile("nuevo.ajustes"), {});
		viejo.setValue("carpetaRoms", "C:\\x");
		const auto c = Procesador::carpetaGuardada(nuevo, viejo);
		probar("la ruta de las ROMs pasa de la carpeta vieja a la nueva", c == "C:\\x" && nuevo.getValue("carpetaRoms") == "C:\\x");
	}
	{
		juce::PropertiesFile viejo(dir.getChildFile("viejo2.ajustes"), {}), nuevo(dir.getChildFile("nuevo2.ajustes"), {});
		viejo.setValue("carpetaRoms", "C:\\x");
		nuevo.setValue("carpetaRoms", "C:\\y");
		probar("si ya hay una ruta nueva, queda esa", Procesador::carpetaGuardada(nuevo, viejo) == "C:\\y");
	}
	probar("los ajustes van a la carpeta Garyware", Procesador::opciones().folderName == "Garyware" && Procesador::opciones().applicationName == "GB-800");
	const auto viejas = Procesador::opcionesViejas();
	probar("primero busca los ajustes del GD-800 y después los del Emulador JD-800",
		viejas[0].folderName == "Garyware" && viejas[0].applicationName == "GD-800" && viejas[1].folderName == "Emulador JD-800");
	dir.deleteRecursively();
}

static std::vector<uint8_t> guardar(Procesador& _p)
{
	juce::MemoryBlock m;
	_p.getStateInformation(m);
	return {static_cast<const uint8_t*>(m.getData()), static_cast<const uint8_t*>(m.getData()) + m.getSize()};
}

static void abrir(Procesador& _p, const std::vector<uint8_t>& _d)
{
	_p.setStateInformation(_d.data(), int(_d.size()));
}

// Espera a que el sinte esté armado, haciendo andar la ventana de mensajes
static void esperar(Procesador& _p)
{
	for(int i = 0; i < 600 && (_p.armando() || !_p.motor()); ++i)
		juce::MessageManager::getInstance()->runDispatchLoopUntil(50);
	juce::MessageManager::getInstance()->runDispatchLoopUntil(300);
}

static float suena(Procesador& _p)
{
	_p.prepareToPlay(44100, 512);
	juce::AudioBuffer<float> b(2, 512);
	float mas = 0;
	for(int i = 0; i < 200; ++i)
	{
		juce::MidiBuffer midi;
		if(i == 10)
			midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);
		b.clear();
		_p.processBlock(b, midi);
		mas = std::max(mas, b.getMagnitude(0, 512));
	}
	return mas;
}

static void color()
{
	probar("los colores van naranja, verde, azul y vuelven", siguiente(ColorLcd::Naranja) == ColorLcd::Verde && siguiente(ColorLcd::Verde) == ColorLcd::Azul && siguiente(ColorLcd::Azul) == ColorLcd::Naranja);
	std::vector<uint8_t> guardado;
	{
		Procesador p;
		esperar(p);
		probar("arranca en naranja", p.colorLcd() == ColorLcd::Naranja);
		p.setColorLcd(ColorLcd::Azul);
		guardado = guardar(p);
	}
	{
		Procesador p;
		esperar(p);
		abrir(p, guardado);
		esperar(p);
		probar("el color de las pantallas se guarda y vuelve", p.colorLcd() == ColorLcd::Azul && guardar(p) == guardado);
	}
	probar("el estado empieza con la marca GD8", guardado.size() > 5 && guardado[0] == 'G' && guardado[1] == 'D' && guardado[2] == '8' && guardado[3] == 1);
	const std::vector<uint8_t> viejo(guardado.begin() + 5, guardado.end());
	{
		Procesador p;
		esperar(p);
		p.setColorLcd(ColorLcd::Verde);
		abrir(p, viejo);
		esperar(p);
		const auto otra = guardar(p);
		probar("un proyecto viejo abre en naranja y con su patch", p.colorLcd() == ColorLcd::Naranja && std::vector<uint8_t>(otra.begin() + 5, otra.end()) == viejo);
		probar("y suena", suena(p) > 0.01f);
	}
	{
		Procesador p;
		esperar(p);
		auto raro = guardado;
		raro[4] = 7;
		abrir(p, raro);
		esperar(p);
		probar("un color desconocido queda en naranja", p.colorLcd() == ColorLcd::Naranja);
		abrir(p, {'G', 'D', '8', 1});
		esperar(p);
		probar("un estado cortado no lo cuelga", p.colorLcd() == ColorLcd::Naranja);
		abrir(p, guardado);
		esperar(p);
		probar("y después abre uno bueno", p.colorLcd() == ColorLcd::Azul && suena(p) > 0.01f);
	}
}

static void todos(juce::Component& _c, std::vector<juce::Component*>& _v)
{
	for(auto* h : _c.getChildren())
	{
		_v.push_back(h);
		todos(*h, _v);
	}
}

static void ventana()
{
	Procesador p;
	esperar(p);
	std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	auto* panel = dynamic_cast<Panel*>(e->getChildComponent(0));
	if(!probar("la ventana tiene el panel", panel != nullptr))
		return;
	// Cada control como está en la pantalla, con su giro. Dos no se pisan si alguna recta paralela a un lado los separa.
	std::vector<std::array<juce::Point<float>, 4>> z;
	for(auto* c : panel->getChildren())
	{
		const auto r = c->getLocalBounds().toFloat().reduced(0.2f);
		z.push_back({panel->getLocalPoint(c, r.getTopLeft()), panel->getLocalPoint(c, r.getTopRight()), panel->getLocalPoint(c, r.getBottomRight()), panel->getLocalPoint(c, r.getBottomLeft())});
	}
	const auto separados = [](const auto& _a, const auto& _b)
	{
		for(const auto* q : {&_a, &_b})
			for(size_t k = 0; k < 2; ++k)
			{
				const auto lado = (*q)[k + 1] - (*q)[k];
				const auto rango = [&](const auto& _c)
				{
					float desde = 1e9f, hasta = -1e9f;
					for(const auto& v : _c)
					{
						const float d = v.x * lado.x + v.y * lado.y;
						desde = std::min(desde, d);
						hasta = std::max(hasta, d);
					}
					return std::pair{desde, hasta};
				};
				const auto a = rango(_a), b = rango(_b);
				if(a.second <= b.first || b.second <= a.first)
					return true;
			}
		return false;
	};
	int pisadas = 0, afuera = 0;
	for(size_t i = 0; i < z.size(); ++i)
	{
		for(const auto& v : z[i])
			afuera += v.x < 0 || v.y < 0 || v.x > float(Panel::Ancho) || v.y > float(Panel::Alto);
		for(size_t j = i + 1; j < z.size(); ++j)
			pisadas += !separados(z[i], z[j]);
	}
	probar("ningún control se pisa (" + std::to_string(pisadas) + ") ni sale del panel (" + std::to_string(afuera) + ")", pisadas == 0 && afuera == 0 && z.size() > 100);

	const auto foto = [&](const juce::String& _nombre)
	{
		const auto archivo = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile(_nombre + ".png");
		archivo.deleteFile();
		juce::FileOutputStream salida(archivo);
		juce::PNGImageFormat().writeImageToStream(e->createComponentSnapshot(e->getLocalBounds(), true, 1.5f), salida);
		printf("       foto: %s\n", archivo.getFullPathName().toRawUTF8());
	};

	std::vector<juce::Component*> hijos;
	todos(*e, hijos);
	juce::Component* pantallas = nullptr;
	int botonesColor = 0;
	for(auto* h : hijos)
	{
		if(h->getTitle() == juce::String::fromUTF8("Color de las pantallas"))
			pantallas = h;
		if(auto* b = dynamic_cast<juce::Button*>(h))
			botonesColor += b->getButtonText() == "LCD";
	}
	if(probar("el color se cambia en la pantalla y ya no hay botón LCD", pantallas != nullptr && botonesColor == 0))
	{
		const auto tocar = [&](const juce::Point<float> _donde, const int _tecla)
		{
			const auto ahora = juce::Time::getCurrentTime();
			const juce::MouseEvent m(juce::Desktop::getInstance().getMainMouseSource(), _donde, juce::ModifierKeys(_tecla), 0, 0, 0, 0, 0, pantallas, pantallas, ahora, _donde, ahora, 1, false);
			pantallas->mouseDown(m);
			pantallas->mouseUp(m);
			return p.colorLcd();
		};
		constexpr int izq = juce::ModifierKeys::leftButtonModifier, der = juce::ModifierKeys::rightButtonModifier;
		const float ancho = float(pantallas->getWidth());
		const juce::Point<float> primera(ancho * 0.2f, 20), segunda(ancho * 0.9f, 20);
		const std::vector<ColorLcd> vistos{tocar(primera, izq), tocar(segunda, izq), tocar(primera, izq)};
		probar("cada clic pasa a verde, azul y naranja, en cualquiera de las dos", vistos == std::vector{ColorLcd::Verde, ColorLcd::Azul, ColorLcd::Naranja});
		probar("soltar afuera o el botón derecho no lo cambian", tocar({-20, -20}, izq) == ColorLcd::Naranja && tocar(primera, der) == ColorLcd::Naranja);
	}

	e->setVisible(true);	// sin esto getComponentAt no encuentra nada
	for(const float escala : {2.0f / 3.0f, 2.0f})
	{
		e->setSize(juce::roundToInt(Panel::Ancho * escala), juce::roundToInt(Panel::Alto * escala));
		int errados = 0, botones = 0;
		for(auto* h : hijos)
			if(dynamic_cast<juce::Button*>(h) && h->isVisible())
			{
				++botones;
				// El centro y cerca de cada esquina: si otro control lo tapa, acá se ve
				const auto r = h->getLocalBounds().toFloat().reduced(2);
				for(const auto donde : {r.getCentre(), r.getTopLeft(), r.getTopRight(), r.getBottomLeft(), r.getBottomRight()})
				{
					const auto punto = e->getLocalPoint(h, donde).roundToInt();
					auto* q = e->getComponentAt(punto);
					if(q != h && !errados++)
						printf("       %s %s en (%d,%d): encontró %s %s\n", h->getTitle().toRawUTF8(), dynamic_cast<juce::Button*>(h)->getButtonText().toRawUTF8(), punto.x, punto.y, q ? typeid(*q).name() : "nada", q ? q->getBounds().toString().toRawUTF8() : "");
				}
			}
		probar("los clics caen donde se dibuja a " + juce::String(escala, 2).toStdString() + ": " + std::to_string(errados) + " errados, en 5 puntos de " + std::to_string(botones) + " botones", errados == 0 && botones > 40);
	}
	e->setSize(Panel::Ancho, Panel::Alto);

	// LAYER y ACTIVE: cada uno con sus luces
	{
		const auto motor = p.motor();
		const auto tocar = [&](const juce::String& _cual)
		{
			for(auto* h : hijos)
				if(auto* b = dynamic_cast<juce::Button*>(h); b && b->getTitle() == _cual)
				{
					b->setState(juce::Button::buttonDown);
					juce::MessageManager::getInstance()->runDispatchLoopUntil(60);
					b->setState(juce::Button::buttonNormal);
				}
			juce::MessageManager::getInstance()->runDispatchLoopUntil(700);
		};
		const auto v = [&] { const auto x = motor->estadoPanel(); return std::pair{int(x.capas), int(x.activos)}; };
		bool bien = v() == std::pair{15, 4};
		tocar("Layer B");
		bien &= v() == std::pair{13, 4};
		tocar("Active A");
		bien &= v() == std::pair{13, 5};
		probar("Layer y Active son independientes", bien);
		foto("gb800-tones");
		tocar("Active A");
		tocar("Layer B");
		probar("y vuelven", v() == std::pair{15, 4});
	}

	// Las curvas siguen a los sliders
	{
		using T = Panel::Envolvente::Tipo;
		const auto hacer = [](const T _t, const std::initializer_list<std::pair<unsigned, int>> _valores)
		{
			jd800::Motor::Panel x;
			x.activos = 1;
			for(const auto& [b, valor] : _valores)
				x.tones[0][b] = uint8_t(valor);
			Panel::Envolvente c(_t);
			c.setSize(200, 25);
			c.mostrar(x);
			return c.puntos(0);
		};
		const auto corta = hacer(T::Tva, {{65, 0}, {66, 50}, {68, 20}, {70, 30}}), larga = hacer(T::Tva, {{65, 100}, {66, 100}, {68, 20}, {70, 30}});
		probar("subir L1 sube el punto y subir T1 lo corre", larga[1].y < corta[1].y && larga[1].x > corta[1].x + 20 && larga[2].y == corta[2].y);
		const auto pitch = hacer(T::Pitch, {{30, 50}, {32, 100}, {35, 0}});
		probar("el pitch arranca en L0, vuelve a la nota y termina en L2", pitch[0].y == pitch[2].y && pitch[1].y < pitch[2].y && pitch[4].y > pitch[3].y);
		bool adentro = true;
		for(const auto t : {T::Pitch, T::Tvf, T::Tva})
			for(const auto& q : hacer(t, {{30, 100}, {31, 100}, {32, 100}, {33, 100}, {34, 100}, {35, 100}, {47, 100}, {48, 100}, {49, 100}, {50, 100}, {51, 100}, {52, 100}, {53, 100}, {54, 100}, {65, 100}, {66, 100}, {67, 100}, {68, 100}, {69, 100}, {70, 100}, {71, 100}}))
				adentro &= q.x >= 0 && q.x <= 200 && q.y >= 0 && q.y <= 25;
		probar("con todo al máximo no se salen", adentro);
	}

	for(const auto& [c, nombre] : {std::pair{ColorLcd::Verde, "gb800-verde"}, {ColorLcd::Azul, "gb800-azul"}, {ColorLcd::Naranja, "gb800-single"}})
	{
		p.setColorLcd(c);
		juce::MessageManager::getInstance()->runDispatchLoopUntil(300);
		foto(nombre);
	}

	// Modo Multi, con los botones de la ventana
	const auto buscar = [&](const juce::String& _nombre)
	{
		for(auto* h : hijos)
			if(auto* b = dynamic_cast<juce::Button*>(h); b && (b->getTitle() == _nombre || b->getButtonText() == _nombre))
				return b;
		return static_cast<juce::Button*>(nullptr);
	};
	const auto esperarMs = [](const int _ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(_ms); };
	const auto apretar = [&](const juce::String& _nombre)
	{
		auto* b = buscar(_nombre);
		if(!b)
			return false;
		b->setState(juce::Button::buttonDown);
		esperarMs(150);
		b->setState(juce::Button::buttonNormal);
		esperarMs(700);
		return true;
	};
	const auto parte = [&] { return p.motor()->estadoPanel().parte; };
	auto* reparto = buscar("Reparto MIDI");
	esperarMs(100);
	probar("en Single el reparto MIDI está apagado", reparto && !reparto->isEnabled() && parte() == 0);
	probar("MULTI entra en Multi", apretar("Multi") && parte() == 1 && reparto->isEnabled());
	probar("Part > pasa a la parte 2", apretar("Parte siguiente") && parte() == 2);
	probar("Part < vuelve a la 1", apretar("Parte anterior") && parte() == 1);
	// Un clic tan rápido que la ventana no llega a dibujarlo: JUCE vuelve a hundir el botón para que se vea
	const auto clicRapido = [&](const juce::String& _nombre)
	{
		juce::Component& c = *buscar(_nombre);
		const auto ahora = juce::Time::getCurrentTime();
		const auto donde = c.getLocalBounds().getCentre().toFloat();
		const juce::MouseEvent m(juce::Desktop::getInstance().getMainMouseSource(), donde, juce::ModifierKeys::leftButtonModifier,
			0, 0, 0, 0, 0, &c, &c, ahora, donde, ahora, 1, false);
		c.mouseDown(m);
		c.mouseUp(m);
		esperarMs(700);
	};
	clicRapido("Parte siguiente");
	probar("un clic rápido cuenta una sola vez: parte " + std::to_string(parte()), parte() == 2);
	clicRapido("Parte anterior");
	probar("y para atrás también: parte " + std::to_string(parte()), parte() == 1);
	const auto pantalla = [&] { return p.motor()->placa().pantalla(0, 1); };
	apretar("Part edit");
	probar("Part edit abre su menú: " + pantalla(), pantalla().starts_with("MIDI Rx channel"));
	apretar("Exit");
	apretar("Special setup");
	probar("Special setup abre el suyo: " + pantalla(), pantalla().starts_with("Setup ?"));
	apretar("Exit");
	esperarMs(8000);
	probar("suena en Multi", suena(p) > 0.01f);
	reparto->triggerClick();
	esperarMs(200);
	probar("el reparto pasa a canales", p.motor()->porCanales() && reparto->getButtonText() == "Por canales");
	const auto estado = guardar(p);
	{
		Procesador otro;
		esperar(otro);
		abrir(otro, estado);
		esperar(otro);
		const auto vuelto = guardar(otro);
		probar("un proyecto en Multi vuelve igual", otro.motor()->estadoPanel().parte == parte() && otro.motor()->porCanales() && vuelto == estado);
	}
	reparto->triggerClick();
	esperarMs(500);
	foto("gb800");
}

int main(const int _argc, char** _argv)
{
	if(_argc < 2)
		return 2;
	const juce::ScopedJuceInitialiser_GUI juceVive;
	_putenv_s("JD800_ROMS", juce::File::getCurrentWorkingDirectory().getChildFile(_argv[1]).getFullPathName().toRawUTF8());
	ajustes();
	color();
	ventana();
	printf(g_fallas ? "%d fallas\n" : "Todo bien\n", g_fallas);
	return g_fallas ? 1 : 0;
}
