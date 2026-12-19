// Pruebas del sistema operativo de reemplazo con programas chiquitos propios.
// No usan el firmware de Roland.
#include "nucleo.h"

#include <cstdio>

using namespace jd800;

namespace
{
	int g_fallas = 0;
	void igual(const char* _que, const unsigned _a, const unsigned _b)
	{
		if(_a == _b)
			return;
		++g_fallas;
		printf("FALLA %s: dio %u, esperaba %u\n", _que, _a, _b);
	}

	struct Banco
	{
		h8500::Machine m{h8500::ChipModel::H8_532, 4};
		Nucleo n{m};
		Banco()
		{
			m.bus().map_ram(0x8000, 0x2000, h8500::BusClass::W8_S3);
			m.bus().map_rom(0x10000, 0x10000, h8500::BusClass::W8_S3);
			n.instalar();
		}
		void tarea(const unsigned _num, const uint16_t _dir, std::initializer_list<uint8_t> _codigo)
		{
			m.bus().load(0x10000u + _dir, _codigo.begin(), _codigo.size());
			const auto pila = uint16_t(0x9000 + _num * 0x80);
			n.crearTarea(_num, 1, _dir, pila, uint16_t(pila + 0x80));
		}
		unsigned leer(const uint32_t _d) { return m.bus().read16(_d); }
		void correr(const unsigned _ms)
		{
			m.run(uint64_t(_ms) * Nucleo::EstadosPorMs);
			if(n.error())
			{
				++g_fallas;
				printf("FALLA núcleo: %s\n", n.textoError().c_str());
			}
		}
	};

	// Código usado: 58 = MOV:I #w,R0   5r = MOV:E #b,Rr   08 1n = TRAPA #n
	//   1D aaaa 08 = ADD:Q.W #1,@a     1D aaaa 9r = MOV.W Rr,@a   1D aaaa 8r = MOV.W @a,Rr   20 = BRA

	void relojPeriodico()
	{
		Banco b;
		b.tarea(2, 0x100, {0x58, 0, 5, 0x08, 0x11,				// vencer cada 5 ms
			0x50, 0x80, 0x08, 0x10,								// esperar
			0x1D, 0x80, 0x02, 0x90, 0x1D, 0x80, 0x00, 0x08,		// guardar el evento y contar
			0x20, 0xF2});
		b.n.arrancar();
		b.correr(52);
		igual("vueltas del reloj", b.leer(0x8000), 10);
		igual("evento de tiempo", b.leer(0x8002), 7);
	}

	// La 2 espera el evento 3 y anota cuánto vale la marca al despertarse
	constexpr std::initializer_list<uint8_t> g_testigo = {0x50, 0x08, 0x08, 0x10, 0x1D, 0x80, 0x02, 0x90,
		0x1D, 0x80, 0x00, 0x81, 0x1D, 0x80, 0x04, 0x91, 0x1D, 0x80, 0x06, 0x08, 0x20, 0xEA};

	void prioridad()
	{
		Banco b;
		b.tarea(2, 0x100, g_testigo);
		b.tarea(5, 0x200, {0x50, 2, 0x51, 3, 0x08, 0x12, 0x1D, 0x80, 0x00, 0x08, 0x50, 0x01, 0x08, 0x10});
		b.n.arrancar();
		b.correr(2);
		igual("despertó una vez", b.leer(0x8006), 1);
		igual("número de evento", b.leer(0x8002), 3);
		igual("se adelantó a la 5", b.leer(0x8004), 0);
		igual("la 5 siguió después", b.leer(0x8000), 1);
	}

	void suspender()
	{
		Banco b;
		b.tarea(2, 0x100, g_testigo);
		b.tarea(5, 0x200, {0x50, 2, 0x08, 0x15, 0x50, 2, 0x51, 3, 0x08, 0x12, 0x1D, 0x80, 0x00, 0x08,
			0x50, 2, 0x08, 0x16, 0x50, 0x01, 0x08, 0x10});
		b.n.arrancar();
		b.correr(2);
		igual("despertó al reanudar", b.leer(0x8006), 1);
		igual("esperó la reanudación", b.leer(0x8004), 1);
	}

	// Una tarea que nunca espera no frena a otra de más prioridad, salvo con interrupciones cerradas
	void interrumpir(const bool _cerradas)
	{
		Banco b;
		b.tarea(2, 0x100, {0x58, 0, 1, 0x08, 0x11, 0x50, 0x80, 0x08, 0x10, 0x1D, 0x80, 0x00, 0x08, 0x20, 0xF6});
		if(_cerradas)
			b.tarea(5, 0x200, {0x0C, 0x07, 0x00, 0x48, 0x20, 0xFE});	// ORC.W #0700,SR ; BRA a sí misma
		else
			b.tarea(5, 0x200, {0x20, 0xFE});
		b.n.arrancar();
		b.correr(10);
		igual(_cerradas ? "cerradas" : "abiertas", b.leer(0x8000) >= 9 ? 1 : 0, _cerradas ? 0 : 1);
	}

	void midi()
	{
		Banco b;
		b.tarea(1, 0x100, {0x58, 0, 20, 0x08, 0x11, 0x50, 0x83, 0x08, 0x13,
			0x1D, 0x80, 0x02, 0x90, 0x1D, 0x80, 0x04, 0x91, 0x1D, 0x80, 0x00, 0x08, 0x20, 0xEE});
		b.n.arrancar();
		b.correr(5);
		igual("todavía nada", b.leer(0x8000), 0);
		b.n.midiEntrada(0x90, 1);
		b.n.midiEntrada(0x3C, 1);
		b.correr(5);
		igual("dos bytes", b.leer(0x8000), 2);
		igual("último byte", b.leer(0x8004) & 0xFF, 0x3C);
		igual("llegó como evento 0", b.leer(0x8002), 0);
		b.correr(15);
		igual("venció la espera", b.leer(0x8002), 7);
	}

	// Un cable MIDI pasa 3,125 bytes por ms, aunque la PC los entregue todos juntos
	void velocidadMidi()
	{
		Banco b;
		b.tarea(1, 0x100, {0x50, 0x01, 0x08, 0x13, 0x1D, 0x80, 0x04, 0x91, 0x1D, 0x80, 0x00, 0x08, 0x20, 0xF2});
		b.n.arrancar();
		b.correr(5);
		for(unsigned i = 0; i < 100; ++i)
			b.n.midiEntrada(uint8_t(i), 1);
		b.correr(16);
		igual("bytes en 16 ms", b.leer(0x8000) >= 49 && b.leer(0x8000) <= 50 ? 1 : 0, 1);
		b.correr(17);
		igual("llegaron todos", b.leer(0x8000), 100);
		igual("en orden", b.leer(0x8004) & 0xFF, 99);
	}
}

int main()
{
	relojPeriodico();
	prioridad();
	suspender();
	interrumpir(false);
	interrumpir(true);
	midi();
	velocidadMidi();
	printf(g_fallas ? "%d fallas\n" : "Núcleo: todo bien\n", g_fallas);
	return g_fallas ? 1 : 0;
}
