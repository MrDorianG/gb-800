// Graba las 108 ondas en Do4, un tone, sin efectos, para compararlas con grabaciones.
// Uso: grabar_ondas <firmware 800> <carpeta ROMs 990> <salida.f32> [dirección valor]...
// Los pares cambian bytes del patch, por ejemplo 126 100: la altura arranca arriba de todo.
// Salida: 108 x 44100 muestras float mono. Va en salida/: es material de Roland.
// Licencia: GPL v3.
#include "../../emulador/tests/banco.h"

int main(const int _argc, char** _argv)
{
	if(_argc < 4)
		return 2;
	std::ifstream f(_argv[1], std::ios::binary);
	Placa placa(Bytes(std::istreambuf_iterator<char>(f), {}));
	Puente puente(placa, Roms990::leer(_argv[2]));
	Banco b{placa, puente, {}};
	arrancar(b);
	neutro(b);
	for(int i = 4; i + 1 < _argc; i += 2)
		b.editar(atoi(_argv[i]), {atoi(_argv[i + 1])});
	std::ofstream sale(_argv[3], std::ios::binary);
	for(int onda = 0; onda < 108; ++onda)
	{
		b.editar(111, {0, onda});
		if(!b.esperar())
			printf("no llegó la onda %d\n", onda + 1);
		b.correr(200);
		b.audio.clear();
		b.midi({0x90, 60, 100});
		b.correr(1010);
		b.midi({0x80, 60, 64});
		std::vector<float> mono(44100);
		for(size_t i = 0; i < mono.size(); ++i)
			mono[i] = (b.audio[2 * i] + b.audio[2 * i + 1]) / 2;
		sale.write(reinterpret_cast<const char*>(mono.data()), std::streamsize(mono.size() * 4));
		b.correr(300);
	}
}
