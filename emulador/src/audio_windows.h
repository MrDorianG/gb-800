// Salida de audio de Windows (WASAPI, modo compartido).
// Licencia: GPL v3.
#pragma once

#include <cstddef>
#include <memory>
#include <vector>

namespace jd800
{
	class AudioWindows
	{
	public:
		// Crear y usar siempre desde el hilo que genera el audio: le pide prioridad a Windows.
		// Usa la salida predeterminada. Lanza std::runtime_error si no hay ninguna.
		explicit AudioWindows(unsigned _frecuencia);
		~AudioWindows();

		// Cuadros (muestras estéreo) que entran en este momento
		size_t lugar();
		// Espera a que se libere lugar, como mucho _ms
		void esperar(unsigned _ms);
		// Manda lo que entre y lo saca del vector
		void enviar(std::vector<float>& _audio);
		// Veces que la placa se quedó sin audio
		unsigned cortes() const;
		double demoraMs() const;

	private:
		struct Interno;
		std::unique_ptr<Interno> m;
	};
}
