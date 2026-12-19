// Carga el VST3 compilado como lo haría un DAW y lo exige.
// Uso: prueba_plugin <archivo .vst3> <carpeta con las ROMs>
// Licencia: GPL v3.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <chrono>
#include <cstdio>
#include <set>
#include <thread>

using Plugin = std::unique_ptr<juce::AudioPluginInstance>;
using Reloj = std::chrono::steady_clock;

static int g_fallas = 0;
static bool probar(const std::string& _n, const bool _b)
{
	printf("%s  %s\n", _b ? "bien " : "FALLA", _n.c_str());
	fflush(stdout);
	g_fallas += !_b;
	return _b;
}

struct Host
{
	juce::AudioPluginFormatManager formatos;
	juce::PluginDescription que;

	Plugin abrir(const double _hz, const int _bloque)
	{
		juce::String error;
		auto p = formatos.createPluginInstance(que, _hz, _bloque, error);
		if(!p)
			throw std::runtime_error(error.toStdString());
		p->setNonRealtime(true);
		p->prepareToPlay(_hz, _bloque);
		return p;
	}
};

struct Nota { double cuando; juce::MidiMessage m; };

static juce::AudioBuffer<float> tocar(juce::AudioPluginInstance& _p, const double _hz, const int _bloque, const double _segundos, const std::vector<Nota>& _notas)
{
	const int total = int(_segundos * _hz);
	juce::AudioBuffer<float> todo(2, total + _bloque), b(2, _bloque);
	todo.clear();
	for(int i = 0; i < total; i += _bloque)
	{
		juce::MidiBuffer midi;
		for(const auto& n : _notas)
			if(const int s = int(n.cuando * _hz); s >= i && s < i + _bloque)
				midi.addEvent(n.m, s - i);
		b.clear();
		_p.processBlock(b, midi);
		for(int c = 0; c < 2; ++c)
			todo.copyFrom(c, i, b, c, 0, _bloque);
	}
	return todo;
}

// Altura por autocorrelación, cerca de la esperada
static double altura(const juce::AudioBuffer<float>& _b, const double _hz, const double _desde, const double _esperada)
{
	const int n = int(_hz * 0.3), d = int(_desde * _hz), p0 = int(_hz / _esperada * 0.9), p1 = int(_hz / _esperada * 1.1) + 1;
	std::vector<double> c(size_t(p1) + 2);
	int mejor = p0;
	for(int p = p0 - 1; p <= p1 + 1; ++p)
	{
		double xy = 0, xx = 1e-20, yy = 1e-20;
		for(int i = 0; i < n; ++i)
		{
			const double a = _b.getSample(0, d + i) + _b.getSample(1, d + i), e = _b.getSample(0, d + i + p) + _b.getSample(1, d + i + p);
			xy += a * e; xx += a * a; yy += e * e;
		}
		c[size_t(p)] = xy / std::sqrt(xx * yy);
		if(p >= p0 && p <= p1 && c[size_t(p)] > c[size_t(mejor)])
			mejor = p;
	}
	const double a = c[size_t(mejor) - 1], b = c[size_t(mejor)], e = c[size_t(mejor) + 1], k = a - 2 * b + e;
	return _hz / (mejor + (k != 0 ? 0.5 * (a - e) / k : 0));
}

static bool iguales(const juce::AudioBuffer<float>& _a, const juce::AudioBuffer<float>& _b, const int _n)
{
	for(int c = 0; c < 2; ++c)
		for(int i = 0; i < _n; ++i)
			if(_a.getSample(c, i) != _b.getSample(c, i))
				return false;
	return true;
}

static juce::MidiMessage escribir(const std::vector<int>& _datos)
{
	std::vector<juce::uint8> s{0x41, 0x10, 0x3D, 0x12};
	int suma = 0;
	for(const int b : _datos) { s.push_back(juce::uint8(b)); suma += b; }
	s.push_back(juce::uint8((128 - suma % 128) % 128));
	return juce::MidiMessage::createSysExMessage(s.data(), int(s.size()));
}

int main(const int _argc, char** _argv)
{
	if(_argc < 3)
		return 2;
	const juce::ScopedJuceInitialiser_GUI juceVive;
	_putenv_s("JD800_ROMS", juce::File::getCurrentWorkingDirectory().getChildFile(_argv[2]).getFullPathName().toRawUTF8());
	try
	{
		Host h;
		h.formatos.addDefaultFormats();
		juce::OwnedArray<juce::PluginDescription> hay;
		for(auto* f : h.formatos.getFormats())
			f->findAllTypesForFile(hay, juce::File::getCurrentWorkingDirectory().getChildFile(_argv[1]).getFullPathName());
		if(!probar("el DAW lo reconoce como instrumento", hay.size() == 1 && hay[0]->isInstrument))
			return 1;
		h.que = *hay[0];
		probar("se llama Garyware GD-800", h.que.manufacturerName == "Garyware" && h.que.name == "GD-800");
		printf("       %s, %s\n", h.que.name.toRawUTF8(), h.que.version.toRawUTF8());

		const auto nota = [](const double _t, const int _n, const double _largo, std::vector<Nota>& _v)
		{
			_v.push_back({_t, juce::MidiMessage::noteOn(1, _n, juce::uint8(100))});
			_v.push_back({_t + _largo, juce::MidiMessage::noteOff(1, _n)});
		};

		// Distintas frecuencias: la misma altura y la misma duración
		for(const double hz : {44100.0, 48000.0, 88200.0, 96000.0, 192000.0})
		{
			auto p = h.abrir(hz, 512);
			// Un solo tone con la primera onda, sin efectos ni modulación: sólo interesa la altura
			std::vector<Nota> notas;
			for(const auto& [dir, datos] : std::vector<std::pair<int, std::vector<int>>>{
				{16, {100, 0, 127}}, {25, {12, 12, 12, 0, 0, 0}}, {33, {1, 1}}, {52, {0, 0, 0, 0, 0, 0, 0}}, {96, {0, 1}},
				{98, {0, 0, 0, 0, 50, 0, 0, 0, 0, 0, 50, 0}}, {110, {0, 0, 0, 48, 50, 0, 12, 1, 0, 50, 50, 0, 0}},
				{123, {50, 10, 10, 50, 0, 50, 0, 0, 50}}, {132, {2, 100, 0, 10, 50, 0, 50, 50}}, {140, {50, 10, 10, 0, 100, 0, 100, 0, 100, 0, 0}},
				{151, {1, 60, 10, 100, 50, 0, 50}}, {158, {50, 10, 10, 0, 100, 0, 100, 0, 100, 10}}})
			{
				std::vector<int> m{0, dir >> 7, dir & 127};
				m.insert(m.end(), datos.begin(), datos.end());
				notas.push_back({0.1 + double(notas.size()) * 0.05, escribir(m)});
			}
			nota(1.5, 69, 1.0, notas);
			const auto a = tocar(*p, hz, 512, 3, notas);
			const double f = altura(a, hz, 1.75, 440);
			int i = int(1.4 * hz);
			while(i < a.getNumSamples() && std::abs(a.getSample(0, i)) < 0.01f)
				++i;
			const double demora = (double(i) / hz - 1.5) * 1000, avisada = p->getLatencySamples() / hz * 1000;
			printf("       %6.0f Hz: La a %.2f Hz, empieza a los %.1f ms, demora avisada %.1f ms, pico %.2f\n", hz, f, demora, avisada, a.getMagnitude(0, a.getNumSamples()));
			probar("afinado y a tiempo a " + std::to_string(int(hz)), std::abs(1200 * std::log2(f / 440)) < 10 && demora > avisada - 1 && demora < avisada + 8);
		}

		// Tamaños de bloque raros
		{
			std::vector<Nota> notas;
			nota(0.5, 60, 1, notas);
			nota(0.7, 64, 1, notas);
			for(const double hz : {44100.0, 48000.0})
			{
				const auto base = tocar(*h.abrir(hz, 512), hz, 512, 2, notas);
				for(const int b : {1, 17, 64, 441, 2048, 8192})
					probar("a " + std::to_string(int(hz)) + ", bloques de " + std::to_string(b) + " suenan idéntico a los de 512",
						iguales(tocar(*h.abrir(hz, b), hz, b, 2, notas), base, int(hz * 1.8)));
			}
		}

		// Darle play: el DAW reinicia el plugin y la primera nota no puede llegar tarde. Y no quedan notas pegadas.
		{
			auto p = h.abrir(44100, 512);
			tocar(*p, 44100, 512, 1.5, {{0.1, juce::MidiMessage::programChange(1, 20)}, {1.2, juce::MidiMessage::noteOn(1, 48, juce::uint8(100))}});
			p->reset();
			const auto cola = tocar(*p, 44100, 512, 4, {});
			printf("       nivel 3 s después de reiniciar con una nota apretada: %.5f\n", cola.getMagnitude(0, 3 * 44100, 44100));
			probar("reiniciar suelta las notas", cola.getMagnitude(0, 3 * 44100, 44100) < 0.002f);
			p->reset();
			std::vector<Nota> notas;
			nota(0, 60, 0.3, notas);
			const auto a = tocar(*p, 44100, 512, 1, notas);
			int i = 0;
			while(i < 44100 && std::abs(a.getSample(0, i)) < 0.01f)
				++i;
			printf("       primera nota después de reiniciar: %.1f ms, demora avisada %.1f ms\n", i / 44.1, p->getLatencySamples() / 44.1);
			probar("la primera nota no se atrasa", i / 44.1 < p->getLatencySamples() / 44.1 + 10);
		}

		// Sliders como parámetros del DAW
		{
			auto p = h.abrir(44100, 512);
			const auto buscar = [](juce::AudioPluginInstance& _p, const char* _n) -> juce::AudioProcessorParameter*
			{
				for(auto* q : _p.getParameters())
					if(q->getName(64) == _n)
						return q;
				throw std::runtime_error(std::string("falta el parámetro ") + _n);
			};
			const auto esperar = [](const int _ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(_ms); };
			const auto estado = [](juce::AudioPluginInstance& _p) { juce::MemoryBlock m; _p.getStateInformation(m); return m; };
			tocar(*p, 44100, 512, 1, {});
			const auto fabrica = estado(*p);
			esperar(800);
			tocar(*p, 44100, 512, 1, {});
			auto* cutoff = buscar(*p, "TVF Cutoff");
			const auto i11 = cutoff->getCurrentValueAsText();
			printf("       %d parámetros; cutoff del I-11: %s\n", p->getParameters().size(), i11.toRawUTF8());
			probar("los sliders toman el valor del patch", i11 == "37");
			probar("y acomodarse no cambia el patch", estado(*p) == fabrica);

			tocar(*p, 44100, 512, 1, {{0.1, juce::MidiMessage::programChange(1, 20)}});
			esperar(800);
			const auto otro = cutoff->getCurrentValueAsText();
			printf("       cutoff del I-35: %s\n", otro.toRawUTF8());
			probar("cambian con el patch", otro != i11);

			cutoff->setValue(0);
			const auto cerrado = tocar(*p, 44100, 512, 1.5, {{0.5, juce::MidiMessage::noteOn(1, 60, juce::uint8(100))}, {1.0, juce::MidiMessage::noteOff(1, 60)}});
			tocar(*p, 44100, 512, 3, {});
			cutoff->setValue(1);
			const auto abierto = tocar(*p, 44100, 512, 1.5, {{0.5, juce::MidiMessage::noteOn(1, 60, juce::uint8(100))}, {1.0, juce::MidiMessage::noteOff(1, 60)}});
			const auto nivel = [](const auto& _b) { return _b.getRMSLevel(0, 22050, 22050); };
			printf("       nivel con el cutoff en 0: %.5f, en 100: %.5f\n", nivel(cerrado), nivel(abierto));
			probar("automatizar el cutoff cambia el sonido", nivel(abierto) > nivel(cerrado) * 2);

			// Los 55: el plugin relee el patch, así que si el firmware no lo tomó el valor se corrige solo
			std::vector<std::pair<juce::AudioProcessorParameter*, juce::String>> puestos;
			for(auto* q : p->getParameters())
				if(puestos.size() < 55)
				{
					q->setValue(float((puestos.size() * 37 + 20) % 128) / 127.0f);
					puestos.push_back({q, {}});
				}
			for(auto& [q, texto] : puestos)
				texto = q->getCurrentValueAsText();
			tocar(*p, 44100, 512, 2, {});
			esperar(1200);
			tocar(*p, 44100, 512, 0.5, {});
			int quedaron = 0;
			for(const auto& [q, texto] : puestos)
				quedaron += q->getCurrentValueAsText() == texto;
			probar("los 55 sliders llegan desde el DAW: " + std::to_string(quedaron), quedaron == 55);

			cutoff->setValue(0.5f);
			tocar(*p, 44100, 512, 1, {});
			const auto guardado = estado(*p);
			const auto quedo = cutoff->getCurrentValueAsText();
			auto q = h.abrir(44100, 512);
			q->setStateInformation(guardado.getData(), int(guardado.getSize()));
			tocar(*q, 44100, 512, 1, {});
			esperar(800);
			tocar(*q, 44100, 512, 1, {});
			auto* deQ = buscar(*q, "TVF Cutoff");
			printf("       guardado con %s, reabierto con %s\n", quedo.toRawUTF8(), deQ->getCurrentValueAsText().toRawUTF8());
			probar("al reabrir vuelve el slider, y no pisa el patch", deQ->getCurrentValueAsText() == quedo && estado(*q) == guardado);
		}

		// Guardar y reabrir el proyecto
		{
			auto p = h.abrir(44100, 512);
			std::vector<Nota> cambios{{0.1, juce::MidiMessage::programChange(1, 33)}, {1.0, escribir({0, 1, 5, 12})}};
			tocar(*p, 44100, 512, 2, cambios);
			juce::MemoryBlock estado, otra;
			p->getStateInformation(estado);
			p.reset();
			std::vector<Nota> notas;
			nota(0.2, 55, 0.6, notas);
			auto q = h.abrir(44100, 512), r = h.abrir(44100, 512), fabrica = h.abrir(44100, 512);
			q->setStateInformation(estado.getData(), int(estado.getSize()));
			q->getStateInformation(otra);
			probar("guardar justo después de abrir no pierde nada", otra == estado);
			r->setStateInformation(estado.getData(), int(estado.getSize()));
			const auto a = tocar(*q, 44100, 512, 1.5, notas), b = tocar(*r, 44100, 512, 1.5, notas), c = tocar(*fabrica, 44100, 512, 1.5, notas);
			q->getStateInformation(otra);
			printf("       el estado ocupa %d bytes\n", int(estado.getSize()));
			probar("vuelve el mismo estado", otra == estado);
			probar("el proyecto reabierto suena siempre igual, y no como uno nuevo", iguales(a, b, 60000) && !iguales(a, c, 60000) && a.getMagnitude(0, 60000) > 0.01f);
			q->setStateInformation("basura", 6);
			tocar(*q, 44100, 512, 0.5, notas);
			probar("un estado dañado no lo cuelga", true);
			q->setStateInformation(estado.getData(), int(estado.getSize()));
			probar("y después se puede abrir uno bueno", tocar(*q, 44100, 512, 1.5, notas).getMagnitude(0, 60000) > 0.01f);
		}

		// Tiempo real con varias instancias, cada una en su hilo como en un DAW
		for(const int cuantas : {1, 2, 3, 4})
		{
			const int bloque = 512;
			const double hz = 48000;
			std::atomic<int> tarde{0}, total{0};
			std::atomic<double> peor{0};
			std::vector<Plugin> ps;
			for(int i = 0; i < cuantas; ++i)
			{
				ps.push_back(h.abrir(hz, bloque));
				tocar(*ps.back(), hz, bloque, 0.5, {});	// espera a que arranque
				ps.back()->setNonRealtime(false);
			}
			std::vector<std::thread> hilos;
			const auto inicio = Reloj::now() + std::chrono::milliseconds(50);
			for(int i = 0; i < cuantas; ++i)
				hilos.emplace_back([&, i]
				{
					juce::AudioBuffer<float> b(2, bloque);
					for(int k = 0; k < int(10 * hz / bloque); ++k)
					{
						juce::MidiBuffer midi;
						if(k % 12 == 0)
							for(const int n : {0, 4, 7})
							{
								midi.addEvent(juce::MidiMessage::noteOff(1, 48 + (k / 12 + 23) % 24 + n), 0);
								midi.addEvent(juce::MidiMessage::noteOn(1, 48 + k / 12 % 24 + n, juce::uint8(90)), 1);
							}
						if(k % 190 == 100)
							midi.addEvent(juce::MidiMessage::programChange(1, (k + i * 7) % 64), 0);
						std::this_thread::sleep_until(inicio + std::chrono::microseconds(int64_t(k * 1e6 * bloque / hz)));
						const auto t = Reloj::now();
						ps[size_t(i)]->processBlock(b, midi);
						const double ms = std::chrono::duration<double, std::milli>(Reloj::now() - t).count();
						++total;
						if(ms > 1000 * bloque / hz)
							++tarde;
						if(ms > peor)
							peor = ms;
					}
				});
			for(auto& t : hilos)
				t.join();
			printf("       %d a la vez: el peor bloque tardó %.1f de %.1f ms, tarde %d de %d\n", cuantas, peor.load(), 1000 * bloque / hz, tarde.load(), total.load());
			if(cuantas == 1)
				probar("una instancia rinde en tiempo real", tarde == 0);
		}

		// Abrir y cerrar seguido, también a mitad de arranque
		for(int i = 0; i < 20; ++i)
		{
			auto p = h.abrir(44100, 256);
			if(i % 2)
				tocar(*p, 44100, 256, 0.1, {});
		}
		probar("20 veces abrir y cerrar", true);
	}
	catch(const std::exception& e)
	{
		printf("ERROR: %s\n", e.what());
		return 1;
	}
	printf(g_fallas ? "\n%d FALLAS\n" : "\nTodo bien\n", g_fallas);
	return g_fallas != 0;
}
