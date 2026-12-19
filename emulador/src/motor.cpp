#include "motor.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <map>
#include <span>
#include <stdexcept>
#include <utility>

namespace jd800
{
	using Bytes = std::vector<uint8_t>;

	// Lo que tarda el 800 en pasar la pantalla de bienvenida (2,5 s). Emularlo lleva unos ms.
	static constexpr unsigned Bienvenida = 3000;
	static constexpr unsigned Patches = 64;
	static constexpr size_t ParteBateria = 0x30;	// la copia guardada de Placa::datosParte, 16 bytes por parte
	static constexpr unsigned Quieto = 300;	// ms sin moverse para tomar un slider como recién agarrado

	static Bytes bateriaDeFabrica(const Bytes& _firmware)
	{
		Placa p(_firmware);
		p.correr(3500);
		p.boton(Placa::BotonConfirmar, true);	// "INITIALIZE [Y/N]"
		p.correr(100);
		p.boton(Placa::BotonConfirmar, false);
		p.correr(1500);
		return p.bateria();
	}

	static unsigned primerActivo(const Bytes& _edicion)
	{
		unsigned t = 0;
		while(t < 3 && !(_edicion[panel::Activos] >> t & 1))
			++t;
		return t;
	}

	// Recorre cada slider de punta a punta y mira en qué queda el patch
	static panel::Curvas medirCurvas(const Bytes& _firmware)
	{
		panel::Curvas r{};
		Placa p(_firmware, bateriaDeFabrica(_firmware));
		p.correr(Bienvenida);
		for(const auto& d : panel::Deslizadores)
		{
			p.slider(d.numero, 40);	// el primer movimiento no cuenta, ver moverSliders
			p.correr(40);
			for(unsigned v = 0; v < 128; ++v)
			{
				p.slider(d.numero, uint8_t(v));
				p.correr(40);
				const auto e = p.edicion();
				r[d.numero][v] = e[panel::InicioTones + primerActivo(e) * panel::TamTone + d.byte];
			}
		}
		return r;
	}

	std::shared_ptr<const Roms> Roms::buscar(const std::filesystem::path& _carpeta)
	{
		static std::mutex s_mutex;
		static std::map<std::filesystem::path, std::weak_ptr<const Roms>> s_cargadas;
		const std::lock_guard lock(s_mutex);
		if(const auto r = s_cargadas[_carpeta].lock())
			return r;

		const auto r = std::make_shared<Roms>();
		std::error_code error;
		for(const auto& [ruta, tam] : archivos(_carpeta, error))
		{
			if(tam != Placa::TamFirmware)
				continue;
			std::ifstream f(ruta, std::ios::binary);
			Bytes datos(std::istreambuf_iterator<char>(f), {});
			if(Placa::esFirmware(datos))
				r->firmware = std::move(datos);
		}
		if(error)
			throw std::runtime_error("No pude abrir la carpeta de las ROMs");
		if(r->firmware.empty())
			throw std::runtime_error("Falta el firmware 1.03 del JD-800");
		r->jd990 = Roms990::leer(_carpeta);
		r->curvas = medirCurvas(r->firmware);
		s_cargadas[_carpeta] = r;
		return r;
	}

	// ---- Estado -----------------------------------------------------------
	//
	//   "JD800E", versión, patch de base, diferencias de la memoria, diferencias del patch en edición
	//
	// Desde la versión 2 sigue un byte con dos banderas: 1 = por canales, 2 = está en Multi. En Multi van
	// además las diferencias de los 5 patches en edición y del kit, contra lo guardado en la memoria.
	// De Multi a Single el 800 descarta esas ediciones, así que en Single no hay nada que guardar.
	//
	// La memoria se compara con la de fábrica, y el patch en edición con el más parecido
	// de los 64 que hay en la memoria. Diferencias: cantidad (16 bits) y, por cada una,
	// posición, largo (16 bits) y los bytes nuevos.

	static constexpr char Firma[] = {'J', 'D', '8', '0', '0', 'E'};
	static constexpr uint8_t Version = 2;
	static constexpr size_t Cabeza = sizeof(Firma) + 2;

	static void poner16(Bytes& _a, const size_t _v)
	{
		_a.push_back(uint8_t(_v >> 8));
		_a.push_back(uint8_t(_v));
	}

	static void restar(Bytes& _salida, const Bytes& _base, const Bytes& _ahora)
	{
		const auto cuantas = _salida.size();
		poner16(_salida, 0);
		size_t n = 0;
		for(size_t i = 0; i < _ahora.size();)
		{
			if(_ahora[i] == _base[i])
			{
				++i;
				continue;
			}
			auto fin = i;
			while(fin < _ahora.size() && _ahora[fin] != _base[fin])
				++fin;
			poner16(_salida, i);
			poner16(_salida, fin - i);
			_salida.insert(_salida.end(), _ahora.begin() + ptrdiff_t(i), _ahora.begin() + ptrdiff_t(fin));
			i = fin;
			++n;
		}
		_salida[cuantas] = uint8_t(n >> 8);
		_salida[cuantas + 1] = uint8_t(n);
	}

	static void sumar(std::span<const uint8_t>& _entrada, Bytes& _datos)
	{
		const auto sacar = [&](const size_t _n)
		{
			if(_entrada.size() < _n)
				throw std::runtime_error("El estado guardado está incompleto");
			const auto r = _entrada.first(_n);
			_entrada = _entrada.subspan(_n);
			return r;
		};
		const auto sacar16 = [&] { const auto b = sacar(2); return size_t(b[0] << 8 | b[1]); };
		for(auto n = sacar16(); n; --n)
		{
			const auto donde = sacar16(), largo = sacar16();
			const auto b = sacar(largo);
			if(donde + largo > _datos.size())
				throw std::runtime_error("El estado guardado está dañado");
			std::copy(b.begin(), b.end(), _datos.begin() + ptrdiff_t(donde));
		}
	}

	static Bytes patchGuardado(const Bytes& _bateria, const unsigned _cual)
	{
		const auto i = _bateria.begin() + ptrdiff_t(Placa::PatchesBateria + _cual * Placa::TamPatchGuardado);
		return {i, i + Placa::TamPatchGuardado};
	}

	static Bytes kitGuardado(const Bytes& _bateria)
	{
		const auto i = _bateria.begin() + ptrdiff_t(Placa::KitBateria);
		return {i, i + Placa::TamKit};
	}

	Bytes Motor::guardar() const
	{
		Bytes bateria, edicion, kit;
		std::array<Bytes, 5> partes;
		std::array<unsigned, 5> patches{};
		bool multi;
		{
			const std::lock_guard lock(m_mutex);
			bateria = m_placa->bateria();
			edicion = m_placa->edicion();
			multi = m_placa->multi();
			for(unsigned p = 0; multi && p < 5; ++p)
			{
				partes[p] = m_placa->edicion(p + 1);
				patches[p] = m_placa->datosParte(p + 1).patch & 63;
			}
			if(multi)
				kit = m_placa->kit();
		}
		if(multi)	// al volver a Single el 800 lo lee de nuevo de la memoria
			edicion = patchGuardado(bateria, 0);
		unsigned base = 0;
		size_t iguales = 0;
		for(unsigned p = 0; p < Patches; ++p)
		{
			const auto g = patchGuardado(bateria, p);
			size_t n = 0;
			for(size_t i = 0; i < g.size(); ++i)
				n += g[i] == edicion[i];
			if(n > iguales)
			{
				iguales = n;
				base = p;
			}
		}
		Bytes r(std::begin(Firma), std::end(Firma));
		r.push_back(Version);
		r.push_back(uint8_t(base));
		restar(r, bateriaDeFabrica(m_roms->firmware), bateria);
		restar(r, patchGuardado(bateria, base), edicion);
		r.push_back(uint8_t((m_porCanales ? 1 : 0) | (multi ? 2 : 0)));
		if(multi)
		{
			for(unsigned p = 0; p < 5; ++p)
				restar(r, patchGuardado(bateria, patches[p]), partes[p]);
			restar(r, kitGuardado(bateria), kit);
		}
		return r;
	}

	// ---- Motor ------------------------------------------------------------

	Motor::Motor(std::shared_ptr<const Roms> _roms, const Bytes& _estado) : m_roms(std::move(_roms))
	{
		auto bateria = bateriaDeFabrica(m_roms->firmware);
		Bytes edicion, kit;
		std::array<Bytes, 5> partes;
		bool multi = false;
		if(!_estado.empty())
		{
			if(_estado.size() < Cabeza || !std::equal(std::begin(Firma), std::end(Firma), _estado.begin()) ||
				_estado[sizeof(Firma)] < 1 || _estado[sizeof(Firma)] > Version || _estado[Cabeza - 1] >= Patches)
				throw std::runtime_error("El estado guardado no es de este sinte, o es de una versión más nueva");
			std::span<const uint8_t> resto(_estado);
			resto = resto.subspan(Cabeza);
			sumar(resto, bateria);
			edicion = patchGuardado(bateria, _estado[Cabeza - 1]);
			sumar(resto, edicion);
			if(_estado[sizeof(Firma)] >= 2)
			{
				if(resto.empty())
					throw std::runtime_error("El estado guardado está incompleto");
				m_porCanales = (resto[0] & 1) != 0;
				multi = (resto[0] & 2) != 0;
				resto = resto.subspan(1);
			}
			for(unsigned p = 0; multi && p < 5; ++p)
			{
				partes[p] = patchGuardado(bateria, bateria[ParteBateria + p * 16] & 63);
				sumar(resto, partes[p]);
			}
			if(multi)
			{
				kit = kitGuardado(bateria);
				sumar(resto, kit);
			}
		}
		m_placa = std::make_unique<Placa>(m_roms->firmware, bateria);
		m_placa->correr(Bienvenida);
		if(multi)	// arranca solo en Multi: ese dato está en la memoria con batería
		{
			for(unsigned i = 0; i < 3000 && !m_placa->multi(); ++i)
				m_placa->correr(1);
			m_placa->correr(500);
			for(unsigned p = 0; p < 5; ++p)
				m_placa->ponerEdicion(partes[p], p + 1);
			m_placa->ponerKit(kit);
		}
		else if(!edicion.empty())
			m_placa->ponerEdicion(edicion);
		m_puente = std::make_unique<Puente>(*m_placa, m_roms->jd990);
		for(unsigned i = 0; i < (multi ? 12000u : 2000u) && !m_puente->sincronizado(); ++i)
		{
			m_silencio.clear();
			m_puente->correr(1, m_silencio);
		}
		m_placa->midiSalida() = [this](const uint8_t _b) { m_salida.write(_b); };
		m_audio.reserve(256);
		for(auto& q : m_pedidos)
			q = -1;
		m_continuos.reserve(64);
	}

	Motor::SampleFrame Motor::renderSample()
	{
		if(m_leido >= m_audio.size())
		{
			const std::lock_guard lock(m_mutex);
			m_audio.clear();
			m_leido = 0;
			ceder();
			m_puente->correr(1, m_audio);
		}
		const SampleFrame r{int32_t(std::lround(m_audio[m_leido] / Escala)), int32_t(std::lround(m_audio[m_leido + 1] / Escala))};
		m_leido += 2;
		return r;
	}

	// Los controles que esperaban, de a uno y sólo si el cable está libre
	void Motor::ceder()
	{
		apretarTones();
		moverSliders();
		while(!m_continuos.empty() && m_placa->nucleo().cableOcupado() < Nucleo::EstadosPorMs)
		{
			const auto c = m_continuos.front();
			m_continuos.erase(m_continuos.begin());
			for(unsigned i = 0; i < synthLib::MidiBufferParser::lengthFromStatusByte(c[0]); ++i)
				m_placa->midiEntrada(c[i]);
		}
	}

	void Motor::tone(const bool _activo, const unsigned _tone)
	{
		const std::lock_guard lock(m_mutex);
		if(m_tones.size() < 16)
			m_tones.emplace_back(_activo, _tone & 3);
	}

	// De a un paso por vez, dándole tiempo al firmware a actualizar las luces, que dicen en qué modo está
	void Motor::apretarTones()
	{
		constexpr unsigned Espera = 40, Intentos = 5;
		if(m_esperaTone)
			--m_esperaTone;
		if(m_tones.empty() || m_esperaTone || !m_placa->panelLibre())
			return;
		const auto [activo, tone] = m_tones.front();
		const bool listo = m_placa->modoActivo() == activo;
		if(m_placa->parte() == Placa::ParteSpecial || (!listo && m_intentosTone == Intentos))
		{
			m_tones.pop_front();
			m_intentosTone = 0;
			return;
		}
		const auto b = listo ? panel::BotonesTone[tone] : panel::BotonLayerActive;
		m_placa->boton(b, true);
		m_placa->boton(b, false);
		m_esperaTone = Espera;
		++m_intentosTone;
		if(listo)
		{
			m_tones.pop_front();
			m_intentosTone = 0;
		}
	}

	// Al cambiar de slider o de patch, el firmware sólo toma nota de la primera posición, y
	// recién hace caso cuando se movió 2 o más. Filtra el temblor del potenciómetro. En el 800
	// de verdad el slider llega moviéndose; acá puede saltar derecho, así que antes va una vecina.
	void Motor::moverSliders()
	{
		if(++m_quieto > Quieto)
			m_ultimoSlider = -1;
		// Con muchos sliders a la vez, el firmware a veces se saltea el último paso de alguno
		if(m_quieto == 100)
		{
			const auto e = edicionElegida();
			const auto tone = primerActivo(e);
			for(const auto& d : panel::Deslizadores)
			{
				auto& m = m_mandados[d.numero];
				int nada = -1;
				if(m.posicion >= 0 && m.repetidos < 3 && e[panel::InicioTones + tone * panel::TamTone + d.byte] != m_roms->curvas[d.numero][size_t(m.posicion)])
				{
					++m.repetidos;
					m_pedidos[d.numero].compare_exchange_strong(nada, m.posicion);
				}
				else
					m = {};
			}
		}
		if(!m_placa->panelLibre())
			return;
		for(size_t n = 0; n < m_pedidos.size(); ++n)
		{
			const int v = m_pedidos[n].exchange(-1);
			if(v < 0)
				continue;
			if(m_ultimoSlider != int(n))
				m_placa->slider(uint8_t(n), uint8_t(v < 4 ? v + 4 : v - 4));
			m_placa->slider(uint8_t(n), uint8_t(v));
			if(m_mandados[n].posicion != v)
				m_mandados[n] = {v, 0};
			m_ultimoSlider = int(n);
			m_quieto = 0;
		}
	}

	// Lo que mueven los sliders. En la Special Part es el único tone de la tecla que se edita: se lo
	// muestra como un patch con sólo el tone A.
	std::vector<uint8_t> Motor::edicionElegida() const
	{
		const auto parte = m_placa->parte();
		if(parte != Placa::ParteSpecial)
			return m_placa->edicion(parte);
		Bytes r(Placa::TamPatchGuardado);
		r[panel::Activos] = 1;
		const auto kit = m_placa->kit();
		const auto i = kit.begin() + ptrdiff_t(Placa::InicioTeclas + m_placa->teclaEditada() * Placa::TamTecla + Placa::InicioToneTecla);
		for(unsigned t = 0; t < 4; ++t)
			std::copy_n(i, panel::TamTone, r.begin() + ptrdiff_t(panel::InicioTones + t * panel::TamTone));
		return r;
	}

	void Motor::ponerPorCanales(const bool _si)
	{
		const std::lock_guard lock(m_mutex);
		m_porCanales = _si;
	}

	void Motor::perilla(const int _pasos)
	{
		const std::lock_guard lock(m_mutex);
		m_placa->perilla(_pasos);
	}

	Motor::Panel Motor::estadoPanel() const
	{
		Panel r;
		std::vector<uint8_t> e;
		{
			const std::lock_guard lock(m_mutex);
			r.luces = m_placa->luces();
			e = edicionElegida();
			r.parte = m_placa->parte();
			r.palette = m_placa->parametroPalette();
		}
		const auto activo = r.tone = primerActivo(e);
		if(r.parte != Placa::ParteSpecial)	// ahí no hay capas: cada tecla es un tone
		{
			r.capas = e[panel::Capas] & 15;
			r.activos = e[panel::Activos] & 15;
		}
		for(unsigned t = 0; t < 4; ++t)
			std::copy_n(e.begin() + ptrdiff_t(panel::InicioTones + t * panel::TamTone), panel::TamTone, r.tones[t].begin());
		const auto poner = [&](const uint8_t _numero, const unsigned _tone, const unsigned _byte, const uint8_t _curva)
		{
			const auto v = r.valores[_numero] = e[panel::InicioTones + _tone * panel::TamTone + _byte];
			// De todas las posiciones que dan ese valor, la del medio
			const auto& c = m_roms->curvas[_curva];
			const auto [desde, hasta] = std::equal_range(c.begin(), c.end(), v);
			const auto media = (desde - c.begin() + std::max<ptrdiff_t>(hasta - c.begin() - 1, desde - c.begin())) / 2;
			r.posiciones[_numero] = uint8_t(std::min<ptrdiff_t>(media, 127));
		};
		for(const auto& d : panel::Deslizadores)
		{
			poner(d.numero, activo, d.byte, d.numero);
			if(d.byte == r.palette)
				for(unsigned t = 0; t < 4; ++t)
					poner(panel::Palette[t], t, d.byte, d.numero);
		}
		return r;
	}

	void Motor::addMidiEvent(const synthLib::SMidiEvent& _e)
	{
		const std::lock_guard lock(m_mutex);
		if(!_e.sysex.empty())
		{
			for(const auto b : _e.sysex)
				m_placa->midiEntrada(b);
			return;
		}
		if(_e.a < 0x80 || _e.a >= 0xF0)
			return;
		if(!alTeclado(_e.a, _e.b, _e.c))
			mandar(_e.a, _e.b, _e.c);
	}

	void Motor::mandar(const uint8_t _a, const uint8_t _b, const uint8_t _c)
	{
		const auto tipo = _a & 0xF0;
		if(tipo == 0xE0 || tipo == 0xD0 || (tipo == 0xB0 && _b == 1))
		{
			controlContinuo(_a, _b, _c);
			return;
		}
		if(tipo == 0x90 && _c)
			m_tocada[_b & 127] = uint8_t((_a & 15) + 1);
		const uint8_t bytes[] = {_a, _b, _c};
		for(unsigned i = 0; i < synthLib::MidiBufferParser::lengthFromStatusByte(_a); ++i)
			m_placa->midiEntrada(bytes[i]);
	}

	void Motor::controlContinuo(const uint8_t _a, const uint8_t _b, const uint8_t _c)
	{
		for(auto& c : m_continuos)
			if(c[0] == _a)	// de los controles, acá sólo entra la modulación
			{
				c = {_a, _b, _c};
				return;
			}
		m_continuos.push_back({_a, _b, _c});
		ceder();
	}

	// En Multi y en modo PARTE, las notas y el pedal entran como si se tocara el teclado del 800, y lo
	// demás va al canal de la parte elegida. Una nota se suelta por donde se apretó, pase lo que pase en
	// el medio. Devuelve false si el mensaje sigue su camino normal.
	bool Motor::alTeclado(const uint8_t _a, const uint8_t _b, const uint8_t _c)
	{
		constexpr uint8_t PorTeclado = 17;
		const auto tipo = _a & 0xF0;
		const bool soltar = tipo == 0x80 || (tipo == 0x90 && !_c);
		const bool activo = m_placa->multi() && !m_porCanales;
		const uint8_t nota = _b & 127;

		if(soltar && m_tocada[nota] == PorTeclado)
		{
			m_placa->tecla(nota, _c, false);
			m_tocada[nota] = 0;
			return true;
		}
		const auto esPedal = tipo == 0xB0 && _b == 64;
		if(esPedal && m_pedal && _c < 64)
		{
			m_placa->pedal(false);
			m_pedal = false;
			return true;
		}
		// Si se cambió de parte o de modo con el bender torcido, la de antes vuelve al reposo
		const auto canal = activo ? m_placa->datosParte(m_placa->parte()).canal : uint8_t(16);
		if(m_canalControles >= 0 && m_canalControles != (activo ? canal : -1))
		{
			if(m_movidos & 1)
				controlContinuo(uint8_t(0xE0 | m_canalControles), 0, 64);
			if(m_movidos & 2)
				controlContinuo(uint8_t(0xD0 | m_canalControles), 0, 0);
			if(m_movidos & 4)
				controlContinuo(uint8_t(0xB0 | m_canalControles), 1, 0);
			m_canalControles = -1;
			m_movidos = 0;
		}
		if(!activo)
			return false;

		if(tipo == 0x90 && !soltar && nota >= Placa::TeclaGrave && nota <= Placa::TeclaAguda)
		{
			if(m_tocada[nota] == PorTeclado)	// el teclado no puede apretar dos veces la misma tecla
				m_placa->tecla(nota, 64, false);
			m_placa->tecla(nota, _c, true);
			m_tocada[nota] = PorTeclado;
			return true;
		}
		if(esPedal)
		{
			if(_c >= 64 && !std::exchange(m_pedal, true))
				m_placa->pedal(true);
			return true;
		}
		if(soltar)
		{
			const auto por = std::exchange(m_tocada[nota], uint8_t(0));
			if(por)
				mandar(uint8_t(0x80 | (por - 1)), nota, tipo == 0x80 ? _c : uint8_t(64));
			return true;
		}
		if(canal > 15)	// en OFF sólo se la puede tocar con el teclado
			return true;
		const uint8_t cual = tipo == 0xE0 ? 1 : tipo == 0xD0 ? 2 : tipo == 0xB0 && _b == 1 ? 4 : 0;
		if(cual)
		{
			const bool reposo = cual == 1 ? _b == 0 && _c == 64 : cual == 2 ? !_b : !_c;
			m_movidos = uint8_t(reposo ? m_movidos & ~cual : m_movidos | cual);
			m_canalControles = canal;
		}
		mandar(uint8_t(tipo | canal), _b, _c);
		return true;
	}

	void Motor::readMidiOut(std::vector<synthLib::SMidiEvent>& _eventos)
	{
		if(m_leido != 2)	// la máquina avanza de a 1 ms: alcanza con mirar después de cada paso
			return;
		const std::lock_guard lock(m_mutex);
		const auto antes = _eventos.size();
		m_salida.getEvents(_eventos);
		// El teclado del 800 manda por MIDI OUT lo que toca. Acá le devolvería al DAW sus propias notas.
		if(m_placa->multi() && !m_porCanales)
			_eventos.erase(std::remove_if(_eventos.begin() + ptrdiff_t(antes), _eventos.end(), [](const synthLib::SMidiEvent& _e)
			{
				return _e.sysex.empty() && _e.a >= 0x80 && _e.a < 0xF0 && (_e.a & 0xF0) != 0xC0;
			}), _eventos.end());
	}

	void Motor::boton(const uint8_t _numero, const bool _apretado)
	{
		const std::lock_guard lock(m_mutex);
		m_placa->boton(_numero, _apretado);
	}

	Placa::Vidrio Motor::vidrio() const
	{
		const std::lock_guard lock(m_mutex);
		return m_placa->vidrio();
	}

	std::string Motor::error() const
	{
		const std::lock_guard lock(m_mutex);
		return m_placa->nucleo().textoError();
	}

	void Motor::correrEnSilencio(const unsigned _ms)
	{
		for(unsigned i = 0; i < _ms; ++i)
		{
			const std::lock_guard lock(m_mutex);
			m_silencio.clear();
			ceder();
			m_puente->correr(1, m_silencio);
		}
	}
}
