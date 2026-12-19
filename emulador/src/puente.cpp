#include "puente.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>

#include "JD-800.hpp"
#include "JD-990.hpp"
#include "JDTools.hpp"

#include "jadeLib/firmwareHacks.h"
#include "jadeLib/jade.h"
#include "jadeLib/jadeSysex.h"
#include "jadeLib/rom.h"

static_assert(sizeof(Patch800) == jd800::Placa::TamPatch);
static_assert(sizeof(Patch990) == jd800::Puente::TamPatch990);

namespace jd800
{
	// Más que lo que tarda un patch entero por el cable (0,2 s) y el 990 en digerirlo.
	// Es un tope para no retener notas para siempre si el 990 rechazara algún valor.
	static constexpr unsigned EsperaMaxima = 1000;
	// Con más tramos cambiados que esto conviene mandar el patch entero
	static constexpr unsigned TramosMaximos = 6;
	static constexpr size_t BytesPorTramo = 4;	// hasta acá JADE lo trata como edición y le marca el ritmo

	std::vector<std::pair<std::filesystem::path, uint64_t>> archivos(const std::filesystem::path& _carpeta, std::error_code& _error)
	{
		namespace fs = std::filesystem;
		std::vector<std::pair<fs::path, uint64_t>> r;
		fs::recursive_directory_iterator i(_carpeta, fs::directory_options::skip_permission_denied, _error);
		for(; !_error && i != fs::recursive_directory_iterator(); i.increment(_error))
		{
			std::error_code e;	// un archivo ilegible no frena la búsqueda
			if(i->is_directory(e) && i.depth() >= 2)
				i.disable_recursion_pending();
			else if(i->is_regular_file(e))
				if(const auto tam = i->file_size(e); !e)
					r.emplace_back(i->path(), tam);
		}
		return r;
	}

	Roms990 Roms990::leer(const std::filesystem::path& _carpeta)
	{
		Roms990 r;
		std::array<std::vector<uint8_t>, jadeLib::WaveRom::ChipCount> chips;
		std::error_code error;
		for(const auto& [ruta, tam] : archivos(_carpeta, error))
		{
			if(tam != jadeLib::Rom::Size && tam != jadeLib::WaveRom::ChipSize)
				continue;
			std::ifstream f(ruta, std::ios::binary);
			std::vector<uint8_t> datos(std::istreambuf_iterator<char>(f), {});
			if(tam == jadeLib::Rom::Size)
			{
				const jadeLib::Rom rom(std::move(datos), "990");
				if(rom.isValid())
					r.firmware = rom.getData();
			}
			else if(const int chip = jadeLib::WaveRom::chipIndex(datos); chip >= 0)
				chips[size_t(chip)] = std::move(datos);
		}
		if(error)
			throw std::runtime_error("No pude abrir la carpeta de las ROMs del 990");
		if(r.firmware.empty())
			throw std::runtime_error("Falta el firmware 1.05 del JD-990");
		const jadeLib::WaveRom ondas(chips);
		if(!ondas.isValid())
			throw std::runtime_error("Faltan ROMs de ondas del JD-990 (son tres, de 2 MiB)");
		r.ondas = ondas.getData();
		return r;
	}

	Puente::Puente(Placa& _placa, const Roms990& _roms)
		: m_placa(_placa), m_jade(std::make_unique<jadeLib::Jade>(_roms.firmware, _roms.ondas)),
		m_multi(_placa, *m_jade, [this](const std::span<const uint8_t> _s) { sysex(_s); })
	{
		if(!m_jade->isValid())
			throw std::runtime_error("El JD-990 no arrancó");
		m_placa.olvidarMensajes();	// lo que pasó antes de conectarlos
	}

	Puente::~Puente() = default;

	void Puente::correr(const uint64_t _ms, std::vector<float>& _audio)
	{
		for(uint64_t i = 0; i < _ms; ++i)
		{
			m_placa.correr(1);
			atenderModo();
			if(m_enMulti)
			{
				if(!m_cambiando)
				{
					m_multi.atender();
					soltarRetenidos();
				}
			}
			else if(!m_cambiando)
			{
				atenderEfectos();
				if(m_recarga != Recarga::Saliendo && m_recarga != Recarga::Volviendo)
					atenderPatch();
			}
			atenderSistema();
			atenderControles();
			atenderVoces();
			m_resto += Frecuencia;
			for(; m_resto >= 1000; m_resto -= 1000)
			{
				const auto [izq, der] = m_jade->renderSample();
				_audio.push_back(float(izq) / 131072.0f);	// 18 bits con signo
				_audio.push_back(float(der) / 131072.0f);
			}
		}
	}

	bool Puente::patchRecibido() const
	{
		std::vector<uint8_t> tiene;
		return jadeLib::fw::readTempPatch(m_jade->sram(), tiene) && tiene == m_patch990;
	}

	bool Puente::sincronizado() const
	{
		if(m_cambiando || m_enMulti != m_placa.multi())
			return false;
		if(m_enMulti)
			return m_multi.completo() && m_jade->firmwareDigested();
		return !m_patch990.empty() && m_patch800 == m_placa.patchEdicion() && patchRecibido() && m_jade->firmwareDigested();
	}

	void Puente::atenderPatch()
	{
		auto ahora = m_placa.patchEdicion();
		const bool quieto = ahora == m_patch800Anterior;	// si no, el 800 puede estar a mitad de una copia
		m_patch800Anterior = ahora;
		// Un patch entero por vez. Si mientras tanto el 800 cambió de nuevo, después va sólo el último:
		// mandarlos todos le arma al 990 una cola de segundos.
		if(m_esperaPatch && !(--m_esperaPatch == 0 || (patchRecibido() && m_jade->firmwareDigested())))
			return;
		if(!quieto)
		{
			m_esperaPatch = std::max(m_esperaPatch, m_retenidos.empty() ? 0u : 1u);	// las notas esperan al patch que viene
			return;
		}
		if(ahora == m_patch800)
		{
			m_esperaPatch = 0;
			for(const auto& c : std::exchange(m_retenidos, {}))
				corto(c.estado, c.dato1, c.dato2);
			return;
		}
		// Hasta que el 800 termina de arrancar ahí no hay un patch. Se nota en el nombre, que es texto.
		if(std::any_of(ahora.begin(), ahora.begin() + 16, [](const uint8_t _b) { return _b < 0x20; }) ||
			std::any_of(ahora.begin(), ahora.end(), [](const uint8_t _b) { return _b > 0x7F; }))
			return;

		Patch800 p800;
		Patch990 p990{};
		std::memcpy(&p800, ahora.data(), sizeof(p800));
		ConvertPatch800To990(p800, p990);
		const auto* bytes = reinterpret_cast<const uint8_t*>(&p990);
		const std::vector<uint8_t> nuevo(bytes, bytes + sizeof(p990));
		m_patch800 = std::move(ahora);

		// Sólo lo que cambió, en tramos cortos
		std::vector<std::pair<size_t, size_t>> tramos;
		if(!m_patch990.empty())
			for(size_t i = 0; i < nuevo.size(); ++i)
				if(nuevo[i] != m_patch990[i])
				{
					if(tramos.empty() || i >= tramos.back().first + BytesPorTramo)
						tramos.push_back({i, 1});
					else
						tramos.back().second = i - tramos.back().first + 1;
				}
		if(m_patch990.empty() || tramos.size() > TramosMaximos || !m_retenidos.empty())
		{
			std::vector<synthLib::SysexBuffer> partes;
			jadeLib::sysex::buildTempPatchDumps(nuevo.data(), partes);
			for(const auto& s : partes)
				sysex(s);
			m_esperaPatch = EsperaMaxima;
		}
		else
			for(const auto& [desde, largo] : tramos)
				sysex(jadeLib::sysex::buildDT1(jadeLib::sysex::makeAddress(jadeLib::sysex::AreaTempPatch, 0,
					uint8_t(desde >> 7), uint8_t(desde & 0x7F)), &nuevo[desde], largo));
		m_patch990 = nuevo;
	}

	void Puente::sysex(const std::span<const uint8_t> _mensaje)
	{
		synthLib::SMidiEvent e(synthLib::MidiEventSource::Host);
		e.sysex.assign(_mensaje.begin(), _mensaje.end());
		m_jade->addMidiEvent(e);
	}

	// Al cambiar de modo el 990 carga otro programa de efectos. Si se lo interrumpe, queda una mezcla.
	static constexpr unsigned MinimoModo = 700, TopeModo = 3000;	// ms. Lo normal son unos 400

	static bool enModo(jadeLib::Jade& _jade, const int _modo)
	{
		return int(jadeLib::fw::playMode(_jade.sram())) == _modo && !_jade.csp(0).isLoadMode() && !_jade.csp(1).isLoadMode();
	}

	void Puente::atenderModo()
	{
		if(m_cambiando)
		{
			++m_msCambio;
			if(m_msCambio < MinimoModo)
				return;
			if(!enModo(*m_jade, m_enMulti))
			{
				if(m_msCambio >= TopeModo)	// no lo escuchó: puede que estuviera arrancando
				{
					modo990(m_enMulti);
					m_msCambio = 0;
				}
				return;
			}
			m_cambiando = false;
			// Al cambiar de modo el 990 se olvida del patch y de los controles
			m_patch800.clear();
			m_patch990.clear();
			m_esperaPatch = 0;
			m_controles = {};
			m_recarga = Recarga::No;
			m_msRecarga = 0;
			if(m_enMulti)
				m_multi.empezar();
		}
		if(m_enMulti == m_placa.multi() || m_recarga == Recarga::Saliendo || m_recarga == Recarga::Volviendo)
			return;
		m_enMulti = !m_enMulti;
		m_cambiando = true;
		m_msCambio = 0;
		m_retenidos.clear();	// eran del otro modo
		m_teclas.reset();
		modo990(m_enMulti);
	}

	// El firmware del 990 tiene una carrera. La tarea que carga un patch deja el número de banda del
	// espectro en 8:8094 y después avisa a la tarea de efectos. Si justo ahí se le acaba el turno, la de
	// efectos puede usar esa misma variable para los interruptores del grupo A. Lee entonces una banda que
	// no existe y escribe sobre el programa de otro efecto, que queda roto hasta que se vuelve a cargar.
	// Pasa una vez en miles de cambios de patch. Se nota porque cambia alguna instrucción que es fija.
	// El detalle está en docs/sinte-completo.md.
	static constexpr size_t TamPrograma = 0x300;
	static constexpr auto InstruccionesFijas = []
	{
		std::array<bool, TamPrograma> fijas{};
		fijas.fill(true);
		for(const int i : {		// las que el firmware sí reescribe, medidas con 4500 ediciones de efectos
			0x0EF, 0x0F0, 0x0F2, 0x0F3, 0x0FD, 0x0FE, 0x0FF, 0x101, 0x102, 0x103, 0x108, 0x10A, 0x11F, 0x123, 0x135, 0x13A,
			0x13D, 0x140, 0x158, 0x15A, 0x15B, 0x15E, 0x161, 0x162, 0x164, 0x165, 0x167, 0x16A, 0x170, 0x173, 0x198, 0x19A,
			0x217, 0x219, 0x22A, 0x22B, 0x22C, 0x22E, 0x22F, 0x230, 0x235, 0x238, 0x241, 0x242, 0x243, 0x245, 0x246, 0x247,
			0x24C, 0x24E, 0x258, 0x259, 0x25A, 0x25C, 0x25D, 0x25E, 0x263, 0x265, 0x26E, 0x26F, 0x270, 0x272, 0x273, 0x274,
			0x27A, 0x27C, 0x285, 0x286, 0x287, 0x289, 0x28A, 0x28B, 0x290, 0x292, 0x29E, 0x2A2, 0x2A7, 0x2A9, 0x2B7, 0x2B8,
			})
			fijas[size_t(i)] = false;
		return fijas;
	}();

	static std::vector<uint32_t> leerPrograma(jadeLib::Jade& _jade)
	{
		const auto& chip = _jade.csp(0).base();
		std::vector<uint32_t> r(TamPrograma);
		for(size_t i = 0; i < TamPrograma; ++i)
			if(InstruccionesFijas[i])
				r[i] = uint32_t(chip.instr0[i] << 16 | chip.instr1[i] << 8 | chip.instr2[i]);
		return r;
	}

	bool Puente::efectosSanos() const { return leerPrograma(*m_jade) == m_programaEfectos; }

	void Puente::modo990(const uint8_t _modo)
	{
		sysex(jadeLib::sysex::buildDT1(jadeLib::sysex::makeAddress(jadeLib::sysex::AreaSystem, 0, 0, 0), &_modo, 1));
	}

	// Para recargar el programa alcanza con pasar el 990 a modo Performance y volver a modo Patch.
	void Puente::atenderEfectos()
	{
		constexpr unsigned CadaCuanto = 20, EsperaTeclas = 5000;	// ms
		++m_msRecarga;
		switch(m_recarga)
		{
		case Recarga::No:
			if(m_msRecarga < CadaCuanto || m_patch990.empty() || m_esperaPatch)
				break;
			m_msRecarga = 0;
			if(m_programaEfectos.empty())
				m_programaEfectos = leerPrograma(*m_jade);
			else if(!efectosSanos())
				m_recarga = Recarga::Pendiente;
			break;
		case Recarga::Pendiente:	// la recarga corta el sonido: mejor sin teclas apretadas
			if(m_esperaPatch || (m_teclas.any() && m_msRecarga < EsperaTeclas))
				break;
			modo990(1);
			m_recarga = Recarga::Saliendo;
			m_msRecarga = 0;
			break;
		case Recarga::Saliendo:
			if((!enModo(*m_jade, 1) || m_msRecarga < MinimoModo) && m_msRecarga < TopeModo)
				break;
			modo990(0);
			m_recarga = Recarga::Volviendo;
			m_msRecarga = 0;
			break;
		case Recarga::Volviendo:
			if((!enModo(*m_jade, 0) || !efectosSanos() || m_msRecarga < MinimoModo) && m_msRecarga < TopeModo)
				break;
			// Al cambiar de modo el 990 se olvida del patch y de los controles
			m_patch800.clear();
			m_patch990.clear();
			m_controles = {};
			m_recarga = Recarga::No;
			m_msRecarga = 0;
			++m_recargas;
			break;
		}
	}

	// Master Tune, filtro de MIX OUT y llaves maestras de efectos. El 990 tiene los mismos, con los
	// mismos valores, en otras direcciones.
	void Puente::atenderSistema()
	{
		const auto s = m_placa.sistema();
		if(s == m_sistema || m_cambiando || (!m_enMulti && m_patch990.empty()) ||	// sin patch, el 800 todavía está arrancando
			s.afinacion > 100 || std::max({s.agudos, s.medios, s.graves}) > 10 || std::max({s.chorus, s.delay, s.reverb}) > 1)
			return;
		const auto mandar = [this](const uint8_t _direccion, const std::array<uint8_t, 3>& _datos, const size_t _cuantos)
		{
			sysex(jadeLib::sysex::buildDT1(jadeLib::sysex::makeAddress(jadeLib::sysex::AreaSystem, 0, 0, _direccion), _datos.data(), _cuantos));
		};
		if(!m_sistema || m_sistema->afinacion != s.afinacion)
			mandar(1, {s.afinacion}, 1);
		const auto filtro = [](const Placa::Sistema& _s) { return std::array{_s.agudos, _s.medios, _s.graves}; };
		const auto llaves = [](const Placa::Sistema& _s) { return std::array{_s.chorus, _s.delay, _s.reverb}; };
		if(!m_sistema || filtro(*m_sistema) != filtro(s))
			mandar(26, filtro(s), 3);
		if(!m_sistema || llaves(*m_sistema) != llaves(s))
			mandar(11, llaves(s), 3);
		m_sistema = s;
	}

	// Pedal, bender, aftertouch y modulación. El 800 los deja en memoria, por parte, y su motor los lee.
	void Puente::atenderControles()
	{
		if(m_cambiando)		// al terminar se mandan todos
			return;
		for(unsigned i = 0; i < (m_enMulti ? Placa::Partes : 1); ++i)
		{
			const auto c = m_placa.controles(i);
			auto& antes = m_controles[i];
			const auto mandar = [&](const unsigned _estado, const unsigned _dato1, const unsigned _dato2)
			{
				corto(uint8_t(_estado | i), uint8_t(_dato1), uint8_t(_dato2));
			};
			if(c.pedal != antes.pedal)
				mandar(0xB0, 64, c.pedal ? 127 : 0);
			if(c.bender != antes.bender)
			{
				// El 800 lo reduce a -255..255; se estira para que los extremos sigan siendo extremos
				const int b = std::clamp(0x2000 + c.bender * 0x2000 / 255, 0, 0x3FFF);
				mandar(0xE0, b & 0x7F, b >> 7);
			}
			if(c.aftertouch != antes.aftertouch)
				mandar(0xD0, std::min<unsigned>(c.aftertouch, 127), 0);
			if(c.modulacion != antes.modulacion)
				mandar(0xB0, 1, std::min<unsigned>(c.modulacion, 127));
			antes = c;
		}
	}

	// Buzón 0:8024. La parte es 0 en Single y de 1 a 6 en Multi.
	void Puente::atenderVoces()
	{
		for(const auto& m : m_placa.mensajesVoces())
		{
			const uint8_t parte = m.datos[6], nota = m.datos[8] & 0x7F, velocidad = m.datos[9];
			if(m.evento == 2 && m_enMulti && parte == 0)	// cortar todo
				for(uint8_t canal = 0; canal < Placa::Partes; ++canal)
					corto(uint8_t(0xB0 | canal), 123, 0);
			if(m_enMulti ? parte < 1 || parte > Placa::Partes : parte != 0)
				continue;	// un resto del otro modo
			const auto canal = uint8_t(m_enMulti ? parte - 1 : 0);
			if(m.evento <= 1)
				m_teclas.set(nota, m.evento == 0);
			else if(m.evento == 2)
				m_teclas.reset();
			if(m.evento == 0)
			{
				// El kit tarda en llegar. Mejor que falte un golpe a que suene otro sonido.
				if(parte == Placa::ParteSpecial && !m_cambiando && m_multi.lista(parte) && !m_multi.teclaLista(nota))
					continue;
				corto(uint8_t(0x90 | canal), nota, std::max<uint8_t>(velocidad, 1));
			}
			else if(m.evento == 1)
				corto(uint8_t(0x80 | canal), nota, velocidad);
			else if(m.evento == 2)
				corto(uint8_t(0xB0 | canal), 123, 0);
		}
		m_placa.olvidarMensajes();
	}

	bool Puente::puedeTocar(const unsigned _canal) const
	{
		if(m_cambiando)
			return false;
		if(m_enMulti)
			return m_multi.lista(_canal + 1);
		return !m_esperaPatch && !m_patch990.empty() && m_recarga != Recarga::Saliendo && m_recarga != Recarga::Volviendo;
	}

	// En Multi cada parte espera por su cuenta
	void Puente::soltarRetenidos()
	{
		for(const auto& c : std::exchange(m_retenidos, {}))
		{
			if(!puedeTocar(c.estado & 15))
				m_retenidos.push_back(c);
			else if((c.estado & 15) != Placa::ParteSpecial - 1 || (c.estado & 0xF0) != 0x90 || m_multi.teclaLista(c.dato1))
				m_jade->addMidiEvent(synthLib::SMidiEvent(synthLib::MidiEventSource::Host, c.estado, c.dato1, c.dato2));
		}
	}

	void Puente::corto(const uint8_t _estado, const uint8_t _dato1, const uint8_t _dato2)
	{
		// En JADE las notas se adelantan al SysEx: hay que esperar al patch acá
		if(puedeTocar(_estado & 15))
			m_jade->addMidiEvent(synthLib::SMidiEvent(synthLib::MidiEventSource::Host, _estado, _dato1, _dato2));
		else
			m_retenidos.push_back({_estado, _dato1, _dato2});
	}
}
