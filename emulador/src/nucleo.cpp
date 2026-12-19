#include "nucleo.h"

#include <algorithm>
#include <cstdio>

using h8500::Cpu;

namespace jd800
{
	namespace
	{
		// Cada vector n salta a "TRAPA #15; RTE". La primera trampa guarda PC, CP
		// y SR en la pila de la tarea. La segunda la atrapa trampa(), que cambia
		// registros y pila. RTE sigue entonces con la tarea elegida.
		constexpr uint16_t g_cabo = 0x0200;
		constexpr uint16_t g_dormir = 0x0210;	// SLEEP; BRA
		constexpr uint16_t g_falla = 0x0220;
		constexpr uint16_t g_finPropio = 0x0230;
		constexpr uint8_t g_relleno = 0xA5;
	}

	Nucleo::Nucleo(h8500::Machine& _m) : m_m(_m) {}

	void Nucleo::instalar()
	{
		auto& bus = m_m.bus();
		const auto poner = [&](const uint32_t _dir, const std::initializer_list<uint8_t> _b)
		{
			bus.load(_dir, _b.begin(), _b.size());
		};
		const auto vector = [&](const unsigned _v, const uint16_t _dir)
		{
			poner(_v * 4, {0, 0, uint8_t(_dir >> 8), uint8_t(_dir)});
		};
		for(unsigned v = 0; v < 64; ++v)
			vector(v, g_falla);
		vector(Cpu::kVecReset, g_dormir);
		for(unsigned n = 0; n < 14; ++n)
			vector(Cpu::kVecTrapaBase + n, g_cabo);

		poner(g_cabo, {0x08, 0x1F, 0x0A});		// TRAPA #15 ; RTE
		poner(g_dormir, {0x1A, 0x20, 0xFD});	// SLEEP ; BRA a SLEEP
		poner(g_falla, {0x08, 0x1E, 0x20, 0xFE});	// TRAPA #14 ; BRA a sí mismo

		m_m.cpu().set_trapa_hook([this](const uint8_t _v) { return trampa(_v); });
	}

	void Nucleo::crearTarea(const unsigned _num, const uint8_t _pagina, const uint16_t _entrada, const uint16_t _pilaInicio, const uint16_t _pilaFin)
	{
		auto& t = m_t[_num];
		t = {};
		t.existe = t.lista = true;
		t.pilaInicio = _pilaInicio;
		t.pilaFin = _pilaFin;
		auto& bus = m_m.bus();
		for(uint32_t a = _pilaInicio; a < _pilaFin; ++a)
			bus.write8(a, g_relleno);
		t.r[7] = uint16_t(_pilaFin - 6);
		bus.write16(t.r[7], 0);						// SR: interrupciones habilitadas
		bus.write16(uint32_t(t.r[7] + 2), _pagina);
		bus.write16(uint32_t(t.r[7] + 4), _entrada);
	}

	void Nucleo::crearTareaNativa(const unsigned _num, std::function<void(uint8_t)> _f)
	{
		m_t[_num] = {};
		m_t[_num].existe = true;
		m_t[_num].nativa = std::move(_f);
	}

	void Nucleo::arrancar()
	{
		crearTarea(Inactiva, 0, g_dormir, 0xFB80, 0xFBA0);
		m_m.reset();
		m_actual = elegir();
		cargar();
		auto& cpu = m_m.cpu();
		auto& g = cpu.regs();
		auto& bus = m_m.bus();
		g.sr = bus.read16(g.r[7]);
		g.cp = uint8_t(bus.read16(uint32_t(g.r[7] + 2)));
		g.pc = bus.read16(uint32_t(g.r[7] + 4));
		g.r[7] = uint16_t(g.r[7] + 6);
		m_m.sched().schedule(m_m.now() + EstadosPorMs, [](void* c, uint64_t, const uint64_t _ahora)
		{
			static_cast<Nucleo*>(c)->pulso(_ahora);
		}, this);
	}

	// ---- Llamadas ---------------------------------------------------------

	bool Nucleo::trampa(const uint8_t _vector)
	{
		const uint8_t n = uint8_t(_vector - Cpu::kVecTrapaBase);
		if(n == 14)
		{
			fallar("excepción o interrupción inesperada");
			return false;
		}
		if(n != 15)
		{
			m_numero = n;
			++m_llamadas[n];
			return true;	// que guarde PC, CP y SR
		}

		guardar();
		auto& yo = m_t[m_actual];
		const auto r0 = uint8_t(yo.r[0]);
		const auto r1 = uint8_t(yo.r[1]);

		switch(m_numero)
		{
		case 0: esperar(r0, false); break;
		case 1:
			yo.periodo = yo.resta = yo.r[0];
			yo.pendientes &= uint8_t(~(1 << EventoTiempo));
			break;
		case 2: mandar(r0, r1); break;
		case 3: esperar(r0, true); break;
		case 4:
			if(midiSalida)
				midiSalida(r1);
			avisar(m_actual, 0, EstadosPorByteMidi);
			esperar(r0, false);
			break;
		case 5:
		case 6:
			// El firmware también pasa números de tarea que no conocemos
			if(r0 < Inactiva && m_t[r0].existe)
				m_t[r0].suspendida = m_numero == 5;
			break;
		default:
			++m_desconocidas;
			break;
		}
		m_actual = elegir();
		cargar();
		return false;
	}

	void Nucleo::esperar(const uint8_t _mascara, const bool _midi)
	{
		auto& t = m_t[m_actual];
		t.espera = _mascara;
		t.recibeMidi = _midi;
		if(_midi && hayMidi())
			t.pendientes |= 1;
		t.lista = entregar(t, t.r);
	}

	// Entrega un evento de los que la tarea espera. Supuesto: primero el de número más bajo.
	bool Nucleo::entregar(Tarea& _t, uint16_t* _r)
	{
		const uint8_t listos = _t.pendientes & _t.espera;
		if(!listos)
			return false;
		uint8_t n = 0;
		while(!(listos & (1 << n)))
			++n;
		_t.pendientes &= uint8_t(~(1 << n));
		_t.espera = 0;
		_r[0] = n;
		if(_t.recibeMidi && n == 0 && hayMidi())
		{
			_r[1] = uint16_t((_r[1] & 0xFF00) | m_midi.front().valor);
			m_midi.pop_front();
		}
		_t.recibeMidi = false;
		return true;
	}

	void Nucleo::mandar(const unsigned _tarea, const uint8_t _evento)
	{
		if(_tarea >= Inactiva || _evento > 7 || !m_t[_tarea].existe)
		{
			char b[96];
			snprintf(b, sizeof(b), "evento %u para la tarea %u, que no existe", _evento, _tarea);
			fallar(b);
			return;
		}
		auto& t = m_t[_tarea];
		if(t.nativa)
		{
			t.nativa(_evento);
			return;
		}
		t.pendientes |= uint8_t(1 << _evento);
		if(!t.lista)
			t.lista = entregar(t, t.r);
	}

	// Gana la tarea lista con el número más bajo, como en el 990.
	unsigned Nucleo::elegir() const
	{
		for(unsigned i = 0; i < Inactiva; ++i)
			if(m_t[i].existe && !m_t[i].nativa && m_t[i].lista && !m_t[i].suspendida)
				return i;
		return Inactiva;
	}

	void Nucleo::guardar()
	{
		auto& t = m_t[m_actual];
		const auto& g = m_m.cpu().regs();
		std::copy(std::begin(g.r), std::end(g.r), t.r);
		t.dp = g.dp; t.ep = g.ep; t.tp = g.tp; t.br = g.br;
		if(t.r[7] < t.pilaInicio || t.r[7] > t.pilaFin)
			fallar("pila fuera de lugar en la tarea " + std::to_string(m_actual));
	}

	void Nucleo::cargar()
	{
		const auto& t = m_t[m_actual];
		auto& g = m_m.cpu().regs();
		std::copy(std::begin(t.r), std::end(t.r), g.r);
		g.dp = t.dp; g.ep = t.ep; g.tp = t.tp; g.br = t.br;
	}

	// ---- Tiempo y chips ---------------------------------------------------

	// Los avisos llegan entre dos instrucciones. Se respetan las secciones con
	// interrupciones cerradas y el código propio de la página 0.
	bool Nucleo::sePuedeInterrumpir()
	{
		const auto& cpu = m_m.cpu();
		const auto& g = cpu.regs();
		if(cpu.interrupt_mask() == 7 || cpu.exception_pending())
			return false;
		if(g.cp == 0 && g.pc < g_finPropio && m_actual != Inactiva)
			return false;
		// La inactiva sólo está a salvo dentro de su propio bucle
		return m_actual != Inactiva || (g.pc >= g_dormir && g.pc < g_falla);
	}

	void Nucleo::cambiarDesdeAfuera()
	{
		const auto nueva = elegir();
		if(nueva == m_actual)
			return;
		auto& cpu = m_m.cpu();
		auto& g = cpu.regs();
		auto& bus = m_m.bus();
		const auto apilar = [&](const uint16_t _v)
		{
			g.r[7] = uint16_t(g.r[7] - 2);
			bus.write16(cpu.stack_addr(g.r[7]), _v);
		};
		apilar(g.pc);
		apilar(g.cp);
		apilar(g.sr);
		guardar();
		m_actual = nueva;
		cargar();
		const auto sacar = [&]
		{
			const auto v = bus.read16(cpu.stack_addr(g.r[7]));
			g.r[7] = uint16_t(g.r[7] + 2);
			return v;
		};
		g.sr = sacar();
		g.cp = uint8_t(sacar());
		g.pc = sacar();
		cpu.set_sleeping(false);
	}

	void Nucleo::pulso(const uint64_t _ahora)
	{
		const auto repetir = [](void* c, uint64_t, const uint64_t _t) { static_cast<Nucleo*>(c)->pulso(_t); };
		if(!sePuedeInterrumpir())
		{
			m_m.sched().schedule(_ahora + 20, repetir, this);
			return;
		}
		for(auto& t : m_t)
		{
			if(!t.existe || !t.resta || --t.resta)
				continue;
			t.resta = t.periodo;
			t.pendientes |= 1 << EventoTiempo;
			if(!t.lista && !t.nativa)
				t.lista = entregar(t, t.r);
		}
		cambiarDesdeAfuera();
		// El próximo pulso cae en la grilla de 1 ms, para no acumular demora
		m_m.sched().schedule((_ahora / EstadosPorMs + 1) * EstadosPorMs, repetir, this);
	}

	void Nucleo::avisar(const unsigned _tarea, const uint8_t _evento, const uint64_t _estados)
	{
		const auto cuando = m_m.now() + std::max<uint64_t>(_estados, 1);
		m_avisos.push_back({cuando, uint8_t(_tarea), _evento});
		m_m.sched().schedule(cuando, [](void* c, uint64_t, const uint64_t _ahora)
		{
			static_cast<Nucleo*>(c)->atenderAvisos(_ahora);
		}, this);
	}

	void Nucleo::atenderAvisos(const uint64_t _ahora)
	{
		if(!sePuedeInterrumpir())
		{
			m_m.sched().schedule(_ahora + 20, [](void* c, uint64_t, const uint64_t _t)
			{
				static_cast<Nucleo*>(c)->atenderAvisos(_t);
			}, this);
			return;
		}
		for(size_t i = 0; i < m_avisos.size();)
		{
			if(m_avisos[i].cuando > _ahora)
			{
				++i;
				continue;
			}
			const auto a = m_avisos[i];
			m_avisos.erase(m_avisos.begin() + ptrdiff_t(i));
			// Si la tarea no está esperando MIDI, el byte queda en la cola y lo toma al volver
			if(a.evento != AvisoMidi)
				mandar(a.tarea, a.evento);
			else if(m_t[a.tarea].recibeMidi && hayMidi())
				mandar(a.tarea, 0);
		}
		cambiarDesdeAfuera();
	}

	void Nucleo::midiEntrada(const uint8_t _byte, const unsigned _tareaMidi)
	{
		m_cableLibre = std::max<uint64_t>(m_cableLibre, m_m.now()) + EstadosPorByteMidi;
		m_midi.push_back({m_cableLibre, _byte});
		avisar(_tareaMidi, AvisoMidi, m_cableLibre - m_m.now());
	}

	// ---- Diagnóstico ------------------------------------------------------

	void Nucleo::fallar(const std::string& _txt)
	{
		if(!m_error.empty())
			return;
		const auto& g = m_m.cpu().regs();
		char b[160];
		const auto sp = g.r[7];
		snprintf(b, sizeof(b), " (tarea %u, volvía a %X:%04X, llamada %u, R0=%04X R1=%04X)", m_actual,
			m_m.bus().read16(uint32_t(sp + 2)) & 0xFF, m_m.bus().read16(uint32_t(sp + 4)), m_numero, g.r[0], g.r[1]);
		m_error = _txt + b;
	}

	Nucleo::Estado Nucleo::estado(const unsigned _num) const
	{
		const auto& t = m_t[_num];
		Estado e{t.existe, t.lista, t.suspendida, t.espera, t.pendientes, 0, 0};
		if(!t.existe || t.nativa)
			return e;
		const auto& bus = m_m.bus();
		while(t.pilaInicio + e.pilaLibre < t.pilaFin && bus.read8(uint32_t(t.pilaInicio + e.pilaLibre)) == g_relleno)
			++e.pilaLibre;
		const auto& g = m_m.cpu().regs();
		e.pc = _num == m_actual ? (uint32_t(g.cp) << 16) | g.pc
			: (uint32_t(bus.read16(uint32_t(t.r[7] + 2)) & 0xFF) << 16) | bus.read16(uint32_t(t.r[7] + 4));
		return e;
	}
}
