#include "placa.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>

using h8500::BusClass;

namespace jd800
{
	bool Placa::esFirmware(const std::vector<uint8_t>& _f)
	{
		return _f.size() == TamFirmware && std::memcmp(&_f[0x1EBA8], "Roland JD-800", 13) == 0;
	}

	Placa::Placa(const std::vector<uint8_t>& _f, const std::vector<uint8_t>& _bateria) : m_maquina(h8500::ChipModel::H8_532, 4), m_nucleo(m_maquina)
	{
		if(_f.size() != TamFirmware)
			throw std::runtime_error("El firmware tiene que medir 262144 bytes");
		if(!esFirmware(_f))
			throw std::runtime_error("El archivo no parece el firmware 1.03 del JD-800");

		auto& bus = m_maquina.bus();

		// Todo lo que no tiene chip pasa por acá, para enterarnos de qué busca el firmware
		bus.map_device(0x0A000, 0x5B80, this, BusClass::W8_S3);
		bus.map_device(0x50000, 0x70000, this, BusClass::W8_S3);
		bus.map_device(0xC8000, 0x8000, this, BusClass::W8_S3);
		bus.map_device(0xD8000, 0x28000, this, BusClass::W8_S3);

		bus.map_ram(0x08000, 0x2000, BusClass::W8_S3);	// compartida entre las dos ROMs
		bus.map_ram(0xC0000, 0x8000, BusClass::W8_S3);	// con batería
		bus.map_ram(0xD0000, 0x8000, BusClass::W8_S3);	// trabajo

		for(const auto [pagina, origen] : {std::pair{1u, 0x10000u}, {2u, 0x20000u}, {3u, 0x30000u}, {4u, 0u}})
		{
			bus.map_rom(pagina << 16, 0x10000, BusClass::W8_S3);
			bus.load(pagina << 16, &_f[origen], 0x10000);
		}

		// Memoria con batería sin inicializar: el firmware lo detecta y ofrece los patches de fábrica
		if(!_bateria.empty() && _bateria.size() != TamBateria)
			throw std::runtime_error("La memoria guardada no tiene el tamaño correcto");
		const std::vector<uint8_t> virgen(TamBateria, 0xFF);
		bus.load(0xC0000, _bateria.empty() ? virgen.data() : _bateria.data(), TamBateria);

		m_nucleo.instalar();

		// Las pilas son nuestras: no sabemos dónde las ponía Roland. Zonas que el
		// firmware visible no toca.
		m_nucleo.crearTarea(TareaMidiEntrada, 1, 0x0000, 0xFBA0, 0xFC20);
		m_nucleo.crearTarea(TareaMidiSalida,  1, 0x0004, 0xFC20, 0xFCA0);
		m_nucleo.crearTarea(TareaPanel,       1, 0x0008, 0xFCA0, 0xFD40);
		m_nucleo.crearTarea(TareaVacia,       1, 0x000C, 0xFD40, 0xFD80);
		m_nucleo.crearTarea(TareaInterprete,  1, 0x0010, 0xFD80, 0xFF80);
		m_nucleo.crearTarea(TareaEntrada,     1, 0x0014, 0x9C00, 0x9D00);
		m_nucleo.crearTarea(TareaMenu,        1, 0x0018, 0x9D00, 0x9F00);
		m_nucleo.crearTarea(TareaLcd,         1, 0x001C, 0x9F00, 0xA000);
		m_nucleo.crearTareaNativa(TareaVoces, [this](const uint8_t _evento)
		{
			Mensaje m{ms(), _evento, {}};
			std::memcpy(m.datos, m_maquina.bus().mem() + 0x8024, sizeof(m.datos));
			m_mensajes.push_back(m);
		});
		m_nucleo.arrancar();

		// La pila interna llega al conversor A/D con fondo de escala en 5 V
		m_maquina.adc().set_input(0, uint16_t(1023 * 3.1 / 5.0));
	}

	std::string Placa::pantalla(const unsigned _cual, const unsigned _linea) const
	{
		std::string s;
		const unsigned desde = _cual ? 24 : 0, ancho = _cual ? 16 : 22;
		for(unsigned c = 0; c < ancho; ++c)
		{
			const auto ch = m_lcd.isDisplayOn() ? m_lcd.getCharacter(_linea, desde + c) : uint8_t(' ');
			s += ch >= 0x20 && ch < 0x7F ? char(ch) : ch < 8 ? '#' : '.';	// # = carácter propio
		}
		return s;
	}

	// Mensaje del panel: cantidad de bytes y después, por botón, tipo y número.
	// Bit 0 del tipo: 0 = apretado, 1 = suelto.
	void Placa::boton(const uint8_t _numero, const bool _apretado)
	{
		m_panelCola.push_back({uint8_t(_apretado ? 0xB0 : 0xB1), _numero});
	}

	void Placa::slider(const uint8_t _numero, const uint8_t _valor)
	{
		m_panelCola.push_back({0x80, _numero, uint8_t(_valor & 0x7F)});
	}

	// C0 gira a la izquierda y C8 a la derecha; después, cuántos pasos
	void Placa::perilla(const int _pasos)
	{
		if(_pasos)
			m_panelCola.push_back({uint8_t(_pasos < 0 ? 0xC0 : 0xC8), uint8_t(std::min(std::abs(_pasos), 127))});
	}

	// Un mensaje por ms como mucho, y sólo si el firmware ya leyó el anterior
	void Placa::enviarPanel()
	{
		if(m_panelEspera && ++m_panelEspera < 50)
			return;
		if(m_panelCola.empty())
			return;
		m_panelEspera = 1;
		const auto& m = m_panelCola.front();
		m_panelMensaje[1] = uint8_t(m.size());
		std::copy(m.begin(), m.end(), &m_panelMensaje[2]);
		m_panelCola.pop_front();
		m_nucleo.avisar(TareaPanel, 0, 1);
	}

	void Placa::correr(const uint64_t _ms)
	{
		for(uint64_t i = 0; i < _ms; ++i)
		{
			enviarPanel();
			m_maquina.run(Nucleo::EstadosPorMs);
		}
	}

	uint8_t Placa::parametroTone(const unsigned _tone, const unsigned _param)
	{
		return m_maquina.bus().read8(0xD3DA2 + InicioTones + _tone * TamTone + _param);
	}

	const uint8_t* Placa::memoria(const uint32_t _d) const
	{
		return const_cast<h8500::Machine&>(m_maquina).bus().mem() + _d;
	}

	// Dónde está el patch en edición: el de Single y, pegados uno al otro, los de las partes 1 a 5
	static uint32_t dondeEdicion(const unsigned _parte)
	{
		return _parte ? 0xD3F22 + (_parte - 1) * uint32_t(Placa::TamPatchGuardado) : 0xD3DA4;
	}

	// Los bytes 49 y 95 del SysEx no se guardan: el firmware manda 0. Los tones van igual.
	std::vector<uint8_t> Placa::patchEdicion(const unsigned _parte) const
	{
		const auto* m = memoria(dondeEdicion(_parte));
		std::vector<uint8_t> p(m, m + 49);
		p.push_back(0);
		p.insert(p.end(), m + 49, m + panel::InicioTones);
		p.push_back(0);
		p.insert(p.end(), m + panel::InicioTones, m + TamPatchGuardado);
		return p;
	}

	std::vector<uint8_t> Placa::bateria() const
	{
		const auto* m = memoria(0xC0000);
		return {m, m + TamBateria};
	}

	std::vector<uint8_t> Placa::edicion(const unsigned _parte) const
	{
		const auto* m = memoria(dondeEdicion(_parte));
		return {m, m + TamPatchGuardado};
	}

	void Placa::ponerEdicion(const std::vector<uint8_t>& _datos, const unsigned _parte)
	{
		m_maquina.bus().load(dondeEdicion(_parte), _datos.data(), std::min(_datos.size(), TamPatchGuardado));
	}

	// ---- Multi. Direcciones medidas: docs/multi.md ----

	bool Placa::multi() const { return *memoria(0xD2801) == 1; }

	unsigned Placa::parte() const
	{
		return multi() ? std::clamp<unsigned>(*memoria(0xD2802), 1, Partes) : 0;
	}

	Placa::Parte Placa::datosParte(const unsigned _parte) const
	{
		const auto* m = memoria(0xD2830 + (_parte - 1) * 16);
		if(_parte == ParteSpecial)
			return {m[0], m[1], 30, m[3], m[4], 0, 0};	// pan y efectos van en cada tecla
		return {m[0], m[1], m[2], m[3], m[4], m[5], m[6]};
	}

	std::vector<uint8_t> Placa::kit() const
	{
		const auto* m = memoria(0xD2890);
		return {m, m + TamKit};
	}

	void Placa::ponerKit(const std::vector<uint8_t>& _datos)
	{
		m_maquina.bus().load(0xD2890, _datos.data(), std::min(_datos.size(), TamKit));
	}

	std::array<uint8_t, 18> Placa::efectosMulti() const
	{
		std::array<uint8_t, 18> r;
		std::copy_n(memoria(0xC1592), r.size(), r.begin());
		return r;
	}

	// En el 800 las teclas las lee la ROM interna que no tenemos. Deja en D:2300 dos bytes por
	// movimiento y le avisa a la tarea 7, que hace el resto: parte, local, transposición y MIDI OUT.
	void Placa::teclado(const uint8_t _que, const uint8_t _valor)
	{
		auto& bus = m_maquina.bus();
		const uint8_t donde = *memoria(0xD49C9), par[] = {_que, _valor}, sigue = uint8_t(donde + 2);
		bus.load(0xD2300 + donde, par, 2);
		bus.load(0xD49C9, &sigue, 1);
		m_nucleo.avisar(TareaInterprete, 1, 1);
	}

	void Placa::tecla(const uint8_t _nota, const uint8_t _velocidad, const bool _apretada)
	{
		if(_nota >= TeclaGrave && _nota <= TeclaAguda)
			teclado(uint8_t(_nota - TeclaGrave | (_apretada ? 0x80 : 0)), uint8_t(_velocidad & 0x7F | (_apretada ? 0x80 : 0)));
	}

	void Placa::pedal(const bool _apretado) { teclado(0x40, _apretado ? 0x80 : 0); }

	Placa::Vidrio Placa::vidrio() const
	{
		Vidrio v;
		v.letras.fill(' ');
		if(m_lcd.isDisplayOn())
			v.letras = m_lcd.getDdRam();
		v.propios = m_lcd.getCgRam();
		if(const auto c = m_lcd.getCursorAddress(); m_lcd.isCursorOn() || m_lcd.isCursorBlinking())
			v.cursor = int(c >= 0x40 ? c - 0x40 + 40 : c);
		return v;
	}

	// En D:4DFC el firmware deja la dirección del byte en cada tone
	static int apuntado(const uint8_t* _m) { return _m[0] << 8 | _m[1]; }

	unsigned Placa::teclaEditada() const
	{
		const int b = apuntado(memoria(0xD4DFC)) - int(0x2890 + InicioTeclas);
		return b >= 0 && b < int(61 * TamTecla) ? unsigned(b) / TamTecla : 24;	// el firmware empieza en C4
	}

	bool Placa::modoActivo() const
	{
		for(const auto n : panel::LucesTone)
			if(m_luces[n] != panel::Luz::Apagada)
				return m_luces[n] == panel::Luz::Titila;
		return *memoria(0xD4E2A) == 5;	// medido: 1 en LAYER, 5 en ACTIVE
	}

	int Placa::parametroPalette() const
	{
		const auto p = parte();
		const int toneA = p == ParteSpecial ? int(0x2890 + InicioTeclas + teclaEditada() * TamTecla + InicioToneTecla)
			: int((dondeEdicion(p) & 0xFFFF) + panel::InicioTones);
		const int b = apuntado(memoria(0xD4DFC)) - toneA;
		return b >= 0 && b < int(TamTone) ? b : -1;
	}

	Placa::Sistema Placa::sistema() const
	{
		const auto* m = const_cast<h8500::Machine&>(m_maquina).bus().mem() + 0xD2800;
		return {m[0], m[6], m[7], m[8], m[9], m[10], m[11]};	// medido escribiéndolos por SysEx
	}

	Placa::Controles Placa::controles(const unsigned _parte) const
	{
		const auto* m = const_cast<h8500::Machine&>(m_maquina).bus().mem() + 0x9360 + _parte * 0x16;
		const auto palabra = [&](const unsigned _d) { return uint16_t(m[_d] << 8 | m[_d + 1]); };
		return {m[1] != 0, int16_t(palabra(2)), palabra(4), palabra(6)};
	}

	uint8_t Placa::read8(const uint32_t _d)
	{
		switch(_d)
		{
		case 0xA000: return m_panelEstado;
		case 0xE017: return 0;		// DSP de efectos: nunca ocupado
		default:
			if(_d > 0xA000 && _d < 0xA010)
			{
				if((_d & 15) == m_panelMensaje[1] + 1u)	// el último byte
					m_panelEspera = 0;
				return m_panelMensaje[_d & 15];
			}
			++m_lecturas[_d];
			return _d < 0x10000 ? uint8_t(0) : uint8_t(0xFF);
		}
	}

	void Placa::write8(const uint32_t _d, const uint8_t _v)
	{
		switch(_d)
		{
		case 0xF104:
		case 0xF105:
			m_lcd.write(_d == 0xF104, _v);
			// Al terminar, el LCD avisa a su tarea. Borrar y volver al inicio tardan 1,6 ms.
			m_nucleo.avisar(TareaLcd, 0, _d == 0xF105 && _v < 4 ? 16000 : 400);
			break;
		case 0xA001:
			m_panelEstado |= 2;		// mensaje hacia el H8/330 en curso
			m_panelOrden[1] = _v;
			++m_escrituras[_d];
			break;
		case 0xA00F:
			m_panelEstado &= ~2;	// completo: lo damos por leído en el acto
			m_panelOrden[15] = _v;
			// Cantidad de bytes y, por luz, qué hacer y cuál
			for(unsigned i = 2; i + 1 < 16 && i <= m_panelOrden[1]; i += 2)
				if(m_panelOrden[i] >= 0x80 && m_panelOrden[i] <= 0x82 && m_panelOrden[i + 1] < m_luces.size())
					m_luces[m_panelOrden[i + 1]] = panel::Luz(m_panelOrden[i] - 0x80);
			++m_escrituras[_d];
			break;
		default:
			if(_d > 0xA001 && _d < 0xA00F)
				m_panelOrden[_d & 15] = _v;
			++m_escrituras[_d];
			break;
		}
	}
}
