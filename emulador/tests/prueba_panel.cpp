// El panel: luces, display, sliders, perilla de ondas. Todo contra el firmware real.
// Uso: prueba_panel <carpeta con todas las ROMs>
// Licencia: GPL v3.
#include "banco.h"
#include "motor.h"

#include <chrono>

using panel::Luz;

static void pulsar(Motor& _m, const uint8_t _boton)
{
	_m.boton(_boton, true);
	_m.correrEnSilencio(60);
	_m.boton(_boton, false);
	_m.correrEnSilencio(400);
}

static int digito(const panel::Luces& _l, const unsigned _cual)
{
	static constexpr uint8_t Dibujos[] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};	// g f e d c b a
	uint8_t d = 0;
	for(unsigned s = 0; s < 7; ++s)
		d |= uint8_t((_l[panel::Segmentos[_cual][s]] != Luz::Apagada) << s);
	const auto i = std::find(std::begin(Dibujos), std::end(Dibujos), d);
	return i == std::end(Dibujos) ? -1 : int(i - std::begin(Dibujos));
}

int main(const int _argc, char** _argv)
{
	if(_argc < 2)
		return 2;
	try
	{
		const auto antes = std::chrono::steady_clock::now();
		const auto roms = Roms::buscar(_argv[1]);
		printf("       cargar las ROMs y medir las curvas: %.2f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - antes).count());
		Motor m(roms);
		const auto byte = [&](const unsigned _tone, const unsigned _b) { return m.placa().edicion()[panel::InicioTones + _tone * panel::TamTone + _b]; };

		// Display
		static constexpr uint8_t Bancos[] = {0x0E, 0x0B, 0x23, 0x0A, 0x09, 0x21, 0x08, 0x0C}, Numeros[] = {0x26, 0x3E, 0x3B, 0x22, 0x3A, 0x39, 0x20, 0x38};
		bool bien = true;
		for(int i = 0; i < 8; ++i)
		{
			pulsar(m, Bancos[i]);
			pulsar(m, Numeros[7 - i]);
			const auto l = m.estadoPanel().luces;
			bien &= digito(l, 0) == i + 1 && digito(l, 1) == 8 - i;
		}
		probar("el display muestra banco y número", bien);
		pulsar(m, Bancos[0]);
		pulsar(m, Numeros[0]);

		// Un grupo de luces y un botón con luz propia. El tone activo del I-11 es el C.
		static constexpr uint8_t Ondas[] = {0x33, 0x34, 0x30, 0x32, 0x31};	// TRI SAW SQU S/H RND
		bien = true;
		for(int i = 0; i < 5; ++i)
		{
			pulsar(m, 0x2E);
			const auto l = m.estadoPanel().luces;
			for(unsigned k = 0; k < 5; ++k)
				bien &= (l[Ondas[k]] == Luz::Prendida) == (byte(2, 5) == k);
		}
		probar("las luces de forma de onda del LFO1 siguen al patch", bien);
		const auto solo = [&] { return m.estadoPanel().luces[0x01] == Luz::Prendida; };
		bien = !solo();
		pulsar(m, 0x01);
		bien &= solo();
		pulsar(m, 0x01);
		probar("SOLO prende y apaga su luz", bien && !solo());
		pulsar(m, 0x12);
		probar("en modo ACTIVE titila el tone activo", m.estadoPanel().luces[0x09] == Luz::Titila && m.estadoPanel().luces[0x0B] == Luz::Apagada);
		pulsar(m, 0x12);

		// LAYER y ACTIVE por separado, aunque el 800 tenga un solo juego de botones
		const auto capas = [&] { return unsigned(m.estadoPanel().capas); };
		const auto activos = [&] { return unsigned(m.estadoPanel().activos); };
		const auto tocar = [&](const bool _activo, const unsigned _t) { m.tone(_activo, _t); m.correrEnSilencio(250); };
		bien = capas() == 15 && activos() == 4;
		tocar(false, 0);
		bien &= capas() == 14 && activos() == 4;
		tocar(true, 1);
		bien &= capas() == 14 && activos() == 6;
		tocar(false, 0);
		bien &= capas() == 15 && activos() == 6;
		tocar(true, 1);
		probar("LAYER cambia sólo los que suenan, y ACTIVE sólo los que se editan", bien && capas() == 15 && activos() == 4);
		tocar(true, 2);
		for(unsigned t = 0; t < 4; ++t)
			tocar(false, t);
		bien = capas() == 0 && activos() == 0;
		tocar(true, 3);
		bien &= capas() == 0 && activos() == 8;
		tocar(true, 3);
		tocar(false, 1);
		bien &= capas() == 2 && activos() == 0;
		probar("también con todas las luces apagadas", bien);
		for(const unsigned t : {0u, 2u, 3u})	// sin esperar entre uno y otro
		{
			m.tone(false, t);
			m.tone(true, t);
		}
		m.correrEnSilencio(1500);
		probar("y apretando varios seguidos sin esperar", capas() == 15 && activos() == 13);
		pulsar(m, 0x2C);
		m.correrEnSilencio(1500);
		const auto antesParte = m.estadoPanel();
		tocar(true, 0);
		tocar(false, 1);
		probar("en Multi cambian los de la parte elegida", antesParte.parte == 1 && activos() == (antesParte.activos ^ 1u) && capas() == (antesParte.capas ^ 2u));
		for(int i = 0; i < 6 && m.estadoPanel().parte != 6; ++i)
			pulsar(m, 0x04);
		const auto kit = m.placa().kit();
		tocar(true, 0);
		tocar(false, 1);
		probar("en la Special Part no hacen nada", m.estadoPanel().parte == 6 && capas() == 0 && activos() == 0 && m.placa().kit() == kit);
		pulsar(m, 0x2D);
		m.correrEnSilencio(1500);
		pulsar(m, Numeros[1]);	// el patch vuelve como estaba guardado
		pulsar(m, Numeros[0]);
		probar("y al volver a Single quedan los del patch", capas() == 15 && activos() == 4);

		// Cada slider, recién cambiado el patch: llega al valor justo y no toca nada más
		std::string mal;
		for(const auto& d : panel::Deslizadores)
			for(const int v : {0, 64, 127, 33})
			{
				pulsar(m, Numeros[1]);
				pulsar(m, Numeros[0]);
				const auto a = m.placa().edicion();
				m.slider(d.numero, uint8_t(v));
				m.correrEnSilencio(300);
				const auto b = m.placa().edicion();
				const size_t donde = panel::InicioTones + 2 * panel::TamTone + d.byte;
				bool ok = b[donde] == roms->curvas[d.numero][size_t(v)] && m.estadoPanel().valores[d.numero] == b[donde] &&
					roms->curvas[d.numero][m.estadoPanel().posiciones[d.numero]] == b[donde];
				for(size_t i = 0; i < a.size(); ++i)
					ok &= i == donde || a[i] == b[i];
				if(!ok)
					mal += std::string(" ") + d.nombre + "@" + std::to_string(v);
			}
		printf("%s", mal.empty() ? "" : ("       mal:" + mal + "\n").c_str());
		probar("los 55 sliders llegan a su valor sin tocar nada más", mal.empty());

		// Todos a la vez, como una automatización
		mal.clear();
		for(const int fin : {100, 80, 64, 30, 110, 13})
		{
			for(int v = 0; v <= fin; ++v)
			{
				for(const auto& d : panel::Deslizadores)
					m.slider(d.numero, uint8_t(v));
				m.correrEnSilencio(10);
			}
			m.correrEnSilencio(600);
			for(const auto& d : panel::Deslizadores)
				if(m.estadoPanel().valores[d.numero] != roms->curvas[d.numero][size_t(fin)])
					mal += std::string(" ") + d.nombre + "@" + std::to_string(fin);
		}
		printf("%s", mal.empty() ? "" : ("       mal:" + mal + "\n").c_str());
		probar("y los 55 juntos durante 1 s también", mal.empty());

		// PALETTE: un tone por slider, sobre el último parámetro tocado
		pulsar(m, Numeros[1]);
		pulsar(m, Numeros[0]);
		m.slider(0x08, 50);
		m.correrEnSilencio(300);
		bien = true;
		for(unsigned t = 0; t < 4; ++t)
		{
			m.slider(panel::Palette[t], uint8_t(20 + t * 30));
			m.correrEnSilencio(200);
		}
		const auto pal = m.estadoPanel();
		for(unsigned t = 0; t < 4; ++t)
			bien &= byte(t, 37) == roms->curvas[0x08][20 + t * 30] && pal.valores[panel::Palette[t]] == byte(t, 37);
		probar("PALETTE mueve el cutoff de cada tone", bien && pal.palette == 37);

		pulsar(m, Numeros[1]);
		pulsar(m, Numeros[0]);
		const int onda = byte(2, 16);
		m.perilla(3);
		m.correrEnSilencio(200);
		const int mas = byte(2, 16);
		m.perilla(-5);
		m.correrEnSilencio(200);
		probar("la perilla cambia la onda para los dos lados", mas == onda + 3 && byte(2, 16) == onda - 2);

		probar("el firmware terminó sin errores", m.error().empty());
	}
	catch(const std::exception& e)
	{
		printf("FALLA  %s\n", e.what());
		return 1;
	}
	printf(g_fallas ? "\n%d fallas\n" : "\nTodo bien\n", g_fallas);
	return g_fallas ? 1 : 0;
}
