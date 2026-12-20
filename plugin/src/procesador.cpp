#include "procesador.h"

#include "ventana.h"

#include <algorithm>
#include <cmath>

static constexpr double FrecuenciaSinte = jd800::Puente::Frecuencia;

// ---- Parámetros -----------------------------------------------------------

Deslizador::Deslizador(Procesador& _p, const jd800::panel::Deslizador& _d)
	: AudioProcessorParameterWithID(juce::ParameterID("slider" + juce::String::toHexString(_d.numero).paddedLeft('0', 2), 1), _d.nombre), dato(_d), m_p(_p)
{
}

void Deslizador::setValue(const float _v)
{
	const int nueva = juce::jlimit(0, 127, juce::roundToInt(_v * 127.0f));
	if(m_posicion.exchange(nueva) == nueva)
		return;		// el DAW repite valores: sólo cuenta si se movió
	m_movido = juce::Time::getMillisecondCounter();
	m_p.mover(dato.numero, nueva);
}

// Como lo muestra el LCD, cuando se puede
juce::String Deslizador::getText(const float _v, int) const
{
	const int p = juce::jlimit(0, 127, juce::roundToInt(_v * 127.0f));
	const auto m = m_p.motor();
	if(!m || dato.cero < 0)
		return juce::String(p);
	const int v = m->curvas()[dato.numero][size_t(p)] - dato.cero;
	return (dato.cero > 0 && v > 0 ? "+" : "") + juce::String(v);
}

float Deslizador::getValueForText(const juce::String& _t) const
{
	const int v = _t.getIntValue();
	const auto m = m_p.motor();
	if(!m || dato.cero < 0)
		return juce::jlimit(0.0f, 1.0f, float(v) / 127.0f);
	const auto& c = m->curvas()[dato.numero];
	return float(std::min<ptrdiff_t>(std::lower_bound(c.begin(), c.end(), juce::jlimit(0, 255, v + dato.cero)) - c.begin(), 127)) / 127.0f;
}

bool Deslizador::seguir(const jd800::Motor& _m, const jd800::Motor::Panel& _e)
{
	// Recién movido: el firmware tarda en aplicarlo
	if(juce::Time::getMillisecondCounter() - m_movido < 600)
		return false;
	int antes = m_posicion;
	if(_m.curvas()[dato.numero][size_t(antes)] == _e.valores[dato.numero])
		return false;
	return m_posicion.compare_exchange_strong(antes, _e.posiciones[dato.numero]);
}

// ---------------------------------------------------------------------------

Procesador::Procesador()
	: AudioProcessor(BusesProperties().withOutput("Salida", juce::AudioChannelSet::stereo(), true)), Thread("JD800 armador")
{
	for(auto& q : m_pedidos)
		q = -1;
	for(const auto& d : jd800::panel::Deslizadores)
	{
		m_deslizadores.push_back(new Deslizador(*this, d));
		addParameter(m_deslizadores.back());
	}
	const auto fija = juce::SystemStats::getEnvironmentVariable("JD800_ROMS", {});	// para las pruebas
	if(fija.isNotEmpty())
		m_carpeta = juce::File(fija);
	else
	{
		juce::PropertiesFile p(opciones());
		for(const auto& o : opcionesViejas())
		{
			juce::PropertiesFile viejo(o);
			if(const auto c = carpetaGuardada(p, viejo); juce::File::isAbsolutePath(c))
			{
				m_carpeta = juce::File(c);
				break;
			}
		}
	}
	m_pedido = m_armando = true;
	startThread();
	startTimerHz(10);
}

Procesador::~Procesador()
{
	stopTimer();
	stopThread(20000);
}

juce::PropertiesFile::Options Procesador::opciones()
{
	juce::PropertiesFile::Options o;	// sólo guarda la ruta de la carpeta
	o.applicationName = "GB-800";
	o.folderName = "Garyware";
	o.filenameSuffix = "ajustes";
	return o;
}

std::array<juce::PropertiesFile::Options, 2> Procesador::opcionesViejas()
{
	auto gd = opciones(), emulador = opciones();
	gd.applicationName = "GD-800";
	emulador.applicationName = emulador.folderName = "Emulador JD-800";
	return {gd, emulador};
}

juce::String Procesador::carpetaGuardada(juce::PropertiesFile& _nuevo, juce::PropertiesFile& _viejo)
{
	if(const auto c = _nuevo.getValue("carpetaRoms"); juce::File::isAbsolutePath(c))
		return c;
	const auto c = _viejo.getValue("carpetaRoms");
	if(juce::File::isAbsolutePath(c))
	{
		_nuevo.setValue("carpetaRoms", c);
		_nuevo.saveIfNeeded();
	}
	return c;
}

// ---- Armar el sinte -------------------------------------------------------

void Procesador::run()
{
	while(!threadShouldExit())
	{
		bool hay;
		{
			const std::lock_guard lock(m_mutex);
			hay = std::exchange(m_pedido, false);
		}
		if(hay)
			armar();
		{
			const std::lock_guard lock(m_mutex);
			if(m_pedido)
				continue;
			m_armando = false;
		}
		wait(-1);
	}
}

void Procesador::armar()
{
	std::vector<uint8_t> estado;
	juce::File carpeta;
	{
		const std::lock_guard lock(m_mutex);
		estado = m_estado;
		carpeta = m_carpeta;
	}
	std::shared_ptr<Sinte> nuevo;
	juce::String aviso;
	try
	{
		if(carpeta == juce::File())
			throw std::runtime_error("Elegí la carpeta donde están las ROMs");
		const auto roms = jd800::Roms::buscar(carpeta.getFullPathName().toWideCharPointer());
		nuevo = std::make_shared<Sinte>(std::make_shared<jd800::Motor>(roms, estado));
	}
	catch(const std::exception& e)
	{
		aviso = juce::String::fromUTF8(e.what());
	}
	{
		const std::lock_guard lock(m_mutex);
		if(m_pedido)
			return;		// mientras tanto pidieron otra cosa
		std::swap(m_sinte, nuevo);
		m_aviso = aviso;
	}
	// el sinte anterior se destruye acá, fuera del hilo del DAW
}

void Procesador::elegirCarpeta(const juce::File& _carpeta)
{
	{
		juce::PropertiesFile p(opciones());
		p.setValue("carpetaRoms", _carpeta.getFullPathName());
		p.saveIfNeeded();
	}
	juce::MemoryBlock actual;
	getStateInformation(actual);	// cambiar de carpeta no pierde el sonido
	{
		const std::lock_guard lock(m_mutex);
		m_carpeta = _carpeta;
		m_pedido = m_armando = true;
	}
	notify();
}

juce::File Procesador::carpeta() const
{
	const std::lock_guard lock(m_mutex);
	return m_carpeta;
}

juce::String Procesador::aviso() const
{
	std::shared_ptr<Sinte> s;
	{
		const std::lock_guard lock(m_mutex);
		if(m_aviso.isNotEmpty())
			return m_aviso;
		s = m_sinte;
	}
	return s ? juce::String::fromUTF8(s->motor->error().c_str()) : juce::String();
}

std::shared_ptr<jd800::Motor> Procesador::motor() const
{
	const std::lock_guard lock(m_mutex);
	return m_sinte ? std::shared_ptr<jd800::Motor>(m_sinte, m_sinte->motor.get()) : nullptr;
}

// ---- Estado ---------------------------------------------------------------

void Procesador::getStateInformation(juce::MemoryBlock& _datos)
{
	std::shared_ptr<Sinte> s;
	{
		const std::lock_guard lock(m_mutex);
		if(!m_pedido && !m_armando)	// si se está armando, lo que vale es lo que se pidió
			s = m_sinte;
	}
	auto estado = s ? s->motor->guardar() : std::vector<uint8_t>();
	const std::lock_guard lock(m_mutex);
	if(s && !m_pedido)
		m_estado = std::move(estado);
	// Marca, color y después lo del sinte. La marca sigue siendo GD8, de cuando se llamaba
	// GD-800: si cambia, los proyectos guardados no abren. Lo que no empieza con la marca es todavía anterior.
	const uint8_t cabeza[] = {'G', 'D', '8', 1, m_color.load()};
	_datos.replaceAll(cabeza, sizeof(cabeza));
	_datos.append(m_estado.data(), m_estado.size());
}

void Procesador::setStateInformation(const void* _datos, const int _tam)
{
	{
		const std::lock_guard lock(m_mutex);
		const auto* d = static_cast<const uint8_t*>(_datos);
		auto n = size_t(std::max(_tam, 0));
		uint8_t color = 0;
		if(n >= 5 && d[0] == 'G' && d[1] == 'D' && d[2] == '8' && d[3] == 1)
		{
			color = d[4] <= 2 ? d[4] : 0;
			d += 5;
			n -= 5;
		}
		m_color = color;
		m_estado.assign(d, d + n);
		m_pedido = m_armando = true;
	}
	notify();
}

// ---- Audio ----------------------------------------------------------------

void Procesador::prepareToPlay(const double _frecuencia, const int _bloque)
{
	m_frecuencia = _frecuencia > 0 ? _frecuencia : FrecuenciaSinte;
	const double paso = FrecuenciaSinte / m_frecuencia;
	m_cola.setSize(2, int(_bloque * paso) + 1024);
	m_cola.clear();
	m_enCola = 0;
	double demora = Colchon;
	for(auto& c : m_conversor)
		c.reset();
	if(paso != 1)
		demora += juce::WindowedSincInterpolator::getBaseLatency();
	setLatencySamples(juce::roundToInt(demora / paso));
	m_entra.reserve(256);
	m_sale.reserve(256);
}

void Procesador::processBlock(juce::AudioBuffer<float>& _audio, juce::MidiBuffer& _midi)
{
	const juce::ScopedNoDenormals sinDenormales;
	const int n = _audio.getNumSamples();
	m_ultimoBloque = juce::Time::getMillisecondCounter();
	teclado.processNextMidiBuffer(_midi, 0, n, true);
	_audio.clear();

	// Al exportar no hay apuro: se espera a que el sinte termine de arrancar
	for(int i = 0; isNonRealtime() && m_armando && i < 20000; ++i)
		juce::Thread::sleep(1);

	std::shared_ptr<Sinte> s;
	if(const std::unique_lock lock(m_mutex, std::try_to_lock); lock.owns_lock())
		s = m_sinte;
	if(!s || n <= 0)
	{
		_midi.clear();
		return;
	}

	entregar(*s->motor);
	const double paso = FrecuenciaSinte / m_frecuencia;
	m_entra.clear();
	m_sale.clear();
	if(m_callar.exchange(false))
	{
		// Sólo lo que haga falta: cada mensaje ocupa 1 ms del cable MIDI y atrasa la nota que sigue
		for(unsigned canal = 0; canal < 16; ++canal)
		{
			if(m_pedales[canal])
				m_entra.emplace_back(synthLib::MidiEventSource::Host, uint8_t(0xB0 | canal), uint8_t(64), uint8_t(0));
			for(unsigned nota = 0; m_apretadas[canal].any() && nota < 128; ++nota)
				if(m_apretadas[canal][nota])
					m_entra.emplace_back(synthLib::MidiEventSource::Host, uint8_t(0x80 | canal), uint8_t(nota), uint8_t(64));
			m_apretadas[canal].reset();
		}
		m_pedales.reset();
	}
	for(const auto m : _midi)
	{
		if(m.numBytes <= 0)
			continue;
		synthLib::SMidiEvent e(synthLib::MidiEventSource::Host);
		e.offset = uint32_t(juce::jlimit(0, n - 1, m.samplePosition) * paso);
		if(m.data[0] == 0xF0)
			e.sysex.assign(m.data, m.data + m.numBytes);
		else
		{
			e.a = m.data[0];
			e.b = m.numBytes > 1 ? m.data[1] : uint8_t(0);
			e.c = m.numBytes > 2 ? m.data[2] : uint8_t(0);
			const unsigned tipo = e.a & 0xF0, canal = e.a & 15;
			if(tipo == 0x80 || tipo == 0x90)
				m_apretadas[canal].set(e.b & 127, tipo == 0x90 && e.c);
			else if(tipo == 0xB0 && e.b == 64)
				m_pedales.set(canal, e.c >= 64);
		}
		m_entra.push_back(std::move(e));
	}

	if(paso == 1)
	{
		const auto* f = s->hilo.process(uint32_t(n), Colchon, m_entra, m_sale);
		for(int i = 0; i < n; ++i)
		{
			_audio.setSample(0, i, float(f[i].first) * jd800::Motor::Escala);
			_audio.setSample(1, i, float(f[i].second) * jd800::Motor::Escala);
		}
	}
	else
	{
		const int hacen = int(std::ceil(n * paso)) + 2, faltan = std::max(0, hacen - m_enCola);
		if(m_enCola + faltan > m_cola.getNumSamples())	// el DAW mandó un bloque más grande que lo avisado
			m_cola.setSize(2, m_enCola + faltan, true);
		const auto* f = s->hilo.process(uint32_t(faltan), Colchon, m_entra, m_sale);
		for(int i = 0; i < faltan; ++i)
		{
			m_cola.setSample(0, m_enCola + i, float(f[i].first) * jd800::Motor::Escala);
			m_cola.setSample(1, m_enCola + i, float(f[i].second) * jd800::Motor::Escala);
		}
		m_enCola += faltan;
		int usadas = 0;
		for(int c = 0; c < 2; ++c)
			usadas = m_conversor[c].process(paso, m_cola.getReadPointer(c), _audio.getWritePointer(c), n);
		m_enCola -= usadas;
		for(int c = 0; c < 2; ++c)
			std::memmove(m_cola.getWritePointer(c), m_cola.getReadPointer(c) + usadas, size_t(m_enCola) * sizeof(float));
	}

	_midi.clear();
	for(const auto& e : m_sale)
	{
		if(!e.sysex.empty())
			_midi.addEvent(e.sysex.data(), int(e.sysex.size()), 0);
		else if(e.a >= 0x80 && e.a < 0xF0)
		{
			const juce::uint8 b[] = {e.a, e.b, e.c};
			_midi.addEvent(b, int(synthLib::MidiBufferParser::lengthFromStatusByte(e.a)), 0);
		}
	}
	m_ultimoBloque = juce::Time::getMillisecondCounter();
}

Deslizador* Procesador::deslizador(const uint8_t _numero) const
{
	for(auto* d : m_deslizadores)
		if(d->dato.numero == _numero)
			return d;
	return nullptr;
}

void Procesador::entregar(jd800::Motor& _m)
{
	for(size_t n = 0; n < m_pedidos.size(); ++n)
		if(const int p = m_pedidos[n].exchange(-1); p >= 0)
			_m.slider(uint8_t(n), uint8_t(p));
}

void Procesador::sincronizar()
{
	const auto m = m_armando ? nullptr : motor();
	if(!m)
		return;
	const auto e = m->estadoPanel();
	bool cambio = false;
	for(auto* d : m_deslizadores)
		cambio |= d->seguir(*m, e);
	if(cambio)
		updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

void Procesador::latir(const unsigned _ms)
{
	if(m_armando || juce::Time::getMillisecondCounter() - m_ultimoBloque < 500)
		return;
	if(const auto m = motor())
	{
		entregar(*m);
		m->correrEnSilencio(_ms);
	}
}

juce::AudioProcessorEditor* Procesador::createEditor() { return new Ventana(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Procesador(); }
