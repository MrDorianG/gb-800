// La placa del JD-800: memoria, LCD y lo mínimo de los demás chips.
// Mapa y nivel de certeza de cada cosa: docs/hardware.md y docs/rom-interna.md.
//
// Licencia: GPL v3.
#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "hardwareLib/hd44780.h"
#include "nucleo.h"
#include "panel.h"

namespace jd800
{
	// Números de tarea. Los marcados como supuestos no se pueden deducir del firmware visible.
	enum Tarea : unsigned
	{
		TareaMidiEntrada = 1,	// supuesto
		TareaMidiSalida = 2,
		TareaPanel = 3,			// supuesto
		TareaVoces = 4,			// la que falta: por ahora sólo anota los mensajes
		TareaVacia = 6,			// supuesto
		TareaInterprete = 7,
		TareaEntrada = 11,
		TareaMenu = 12,
		TareaLcd = 13
	};

	class Placa final : h8500::Device
	{
	public:
		static constexpr size_t TamFirmware = 0x40000;

		// Memoria con batería: C:0000-7FFF
		static constexpr size_t TamBateria = 0x8000;

		// Lanza std::runtime_error si la imagen no es un firmware de JD-800.
		// Sin _bateria la memoria arranca virgen: el firmware ofrece cargar los patches de fábrica.
		explicit Placa(const std::vector<uint8_t>& _firmware, const std::vector<uint8_t>& _bateria = {});
		static bool esFirmware(const std::vector<uint8_t>& _datos);

		std::vector<uint8_t> bateria() const;
		// Los 64 patches internos dentro de esa memoria, y el que se está editando. Mismo orden en los dos.
		static constexpr size_t PatchesBateria = 0x15A4, TamPatchGuardado = 382;
		// Parte 0: el de Single. 1 a 5: los de cada parte en Multi.
		std::vector<uint8_t> edicion(unsigned _parte = 0) const;
		void ponerEdicion(const std::vector<uint8_t>& _datos, unsigned _parte = 0);

		// --- Modo Multi ---
		static constexpr unsigned Partes = 6, ParteSpecial = 6;	// 5 con un patch y la Special, de 1 a 6
		bool multi() const;
		unsigned parte() const;			// la elegida, de 1 a 6. 0 = Single
		struct Parte
		{
			uint8_t patch, nivel, pan, canal, salida, modoEfectos, nivelEfectos;	// canal 16 = OFF
			bool operator==(const Parte&) const = default;
		};
		Parte datosParte(unsigned _parte) const;
		// Special Setup en edición, en el orden del SysEx: 10 bytes comunes y 61 teclas de 88
		static constexpr size_t TamKit = 5378, InicioTeclas = 10, TamTecla = 88, InicioToneTecla = 16, KitBateria = 0x90;
		std::vector<uint8_t> kit() const;
		void ponerKit(const std::vector<uint8_t>& _datos);
		std::array<uint8_t, 18> efectosMulti() const;	// delay (7), chorus (5) y reverb (6)
		static constexpr size_t MultiBateria = 0x7525;	// el modo con que se apagó

		// El teclado propio: toca la parte elegida, sin pasar por un canal MIDI
		static constexpr uint8_t TeclaGrave = 36, TeclaAguda = 96;
		void tecla(uint8_t _nota, uint8_t _velocidad, bool _apretada);
		void pedal(bool _apretado);

		void correr(uint64_t _ms);
		uint64_t ms() const { return m_maquina.now() / Nucleo::EstadosPorMs; }

		Nucleo& nucleo() { return m_nucleo; }
		h8500::Machine& maquina() { return m_maquina; }

		// El JD-800 tiene dos pantallas que comparten un controlador:
		// 22 x 2 a la izquierda y 16 x 2 a la derecha.
		std::string pantalla(unsigned _cual, unsigned _linea) const;
		// Lo mismo, pero como lo tiene el controlador: códigos de carácter y los 8 caracteres propios
		struct Vidrio { std::array<uint8_t, 80> letras{}; std::array<uint8_t, 64> propios{}; int cursor = -1; };
		Vidrio vidrio() const;
		uint64_t cambiosLcd() const { return m_lcd.getContentGeneration(); }

		// Botones, por el número con que el panel los manda. Ver docs/rom-interna.md.
		enum Boton : uint8_t
		{
			BotonConfirmar = 0x19, BotonMulti = 0x2C, BotonTune = 0x15, BotonExit = 0x18,
			BotonPrueba1 = 0x0F, BotonPrueba2 = 0x27, BotonPrueba3 = 0x18	// 1 y 2 apretados y después 3, en Multi: modo de prueba
		};
		void boton(uint8_t _numero, bool _apretado);
		// Sliders, por el número con que el panel los manda. Valor de 0 a 127.
		enum Slider : uint8_t { SliderCutoff = 0x08 };
		void slider(uint8_t _numero, uint8_t _valor);
		// La perilla de ondas: pasos hacia la derecha, o negativos hacia la izquierda
		void perilla(int _pasos);
		bool panelLibre() const { return m_panelCola.empty(); }
		const panel::Luces& luces() const { return m_luces; }

		// Parámetro de un tone (0 a 3) del patch que se está editando, tal como lo guarda el firmware
		static constexpr unsigned ParamCutoff = 0x25, TamTone = 0x48, InicioTones = 0x60;
		uint8_t parametroTone(unsigned _tone, unsigned _param);
		// El patch en edición entero, en el orden del SysEx
		static constexpr size_t TamPatch = 384;
		std::vector<uint8_t> patchEdicion(unsigned _parte = 0) const;

		// Para qué están los botones TONE A a D: ACTIVE (qué tones se editan) o LAYER (cuáles suenan).
		// Las luces lo dicen, titilando; si están todas apagadas, hay que mirar la memoria.
		bool modoActivo() const;

		// Cuál de los 72 bytes del tone mueven los sliders PALETTE: el último que se tocó. O -1.
		int parametroPalette() const;
		// Tecla de la Special Part que se edita, de 0 a 60
		unsigned teclaEditada() const;

		// Principio del área de sistema, en el orden del SysEx (manual, página V-60)
		struct Sistema
		{
			uint8_t afinacion;				// 0 a 100. 50 = La a 440 Hz
			uint8_t agudos, medios, graves;	// filtro de MIX OUT, 0 a 10. 5 = plano
			uint8_t chorus, delay, reverb;	// llaves maestras de efectos
			bool operator==(const Sistema&) const = default;
		};
		Sistema sistema() const;

		// Lo que el firmware le deja al motor de voces en 0:9360, por parte
		struct Controles { bool pedal; int16_t bender; uint16_t aftertouch, modulacion; };	// bender: -255 a 255
		Controles controles(unsigned _parte) const;

		// MIDI IN y MIDI OUT del sinte
		void midiEntrada(const uint8_t _byte) { m_nucleo.midiEntrada(_byte, TareaMidiEntrada); }
		std::function<void(uint8_t)>& midiSalida() { return m_nucleo.midiSalida; }

		struct Mensaje { uint64_t ms; uint8_t evento; uint8_t datos[32]; };	// copia de 0:8024-8043
		const std::vector<Mensaje>& mensajesVoces() const { return m_mensajes; }
		void olvidarMensajes() { m_mensajes.clear(); }
		// Accesos a direcciones sin chip emulado: dirección -> cantidad
		const std::map<uint32_t, uint32_t>& lecturasSinChip() const { return m_lecturas; }
		const std::map<uint32_t, uint32_t>& escriturasSinChip() const { return m_escrituras; }

	private:
		uint8_t read8(uint32_t _d) override;
		void write8(uint32_t _d, uint8_t _v) override;
		void enviarPanel();
		void teclado(uint8_t _que, uint8_t _valor);
		const uint8_t* memoria(uint32_t _d) const;

		h8500::Machine m_maquina;
		Nucleo m_nucleo;
		hwLib::Hd44780 m_lcd{40, 2};
		uint8_t m_panelEstado = 0;
		unsigned m_panelEspera = 0;		// ms que el último mensaje lleva sin que lo lean
		uint8_t m_panelMensaje[16]{};	// lo que el H8/330 le deja a la CPU
		uint8_t m_panelOrden[16]{};		// lo que la CPU le manda al H8/330: luces
		panel::Luces m_luces{};
		std::deque<std::vector<uint8_t>> m_panelCola;	// mensajes que esperan su turno
		std::vector<Mensaje> m_mensajes;
		std::map<uint32_t, uint32_t> m_lecturas, m_escrituras;
	};
}
