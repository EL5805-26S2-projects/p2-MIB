/* Pruebas de la factory de instrumentos: devuelve las clases del grupo.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: El arnés de evaluación crea los instrumentos solo por la
 * factory (CON-2), así que debe entregar las clases propias.
 */

#include <gtest/gtest.h>

#include "instruments/factory.h"
#include "instruments/mib_oscilloscope.h"
#include "instruments/mib_spectrogram.h"
#include "instruments/mib_spectrum_analyzer.h"

TEST(FactoryTest, CreatesTheGroupOscilloscope) {
  const auto scope = instruments::make_oscilloscope();
  EXPECT_NE(dynamic_cast<instruments::mib_oscilloscope*>(scope.get()), nullptr);
}

TEST(FactoryTest, CreatesTheGroupSpectrumAnalyzer) {
  const auto analyzer = instruments::make_spectrum_analyzer();
  EXPECT_NE(dynamic_cast<instruments::mib_spectrum_analyzer*>(analyzer.get()),
            nullptr);
}

TEST(FactoryTest, CreatesTheGroupSpectrogram) {
  const auto spectrogram = instruments::make_spectrogram();
  EXPECT_NE(dynamic_cast<instruments::mib_spectrogram*>(spectrogram.get()),
            nullptr);
}