/* Pruebas de la reducción a un valor por celda: el de mayor magnitud, con
 * su fase.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #25, decisión 3 (segunda etapa del estimador).
 *
 * Modificación: pruebas de la sobrecarga con índices.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #32 (M3-02), ver include/dsp/cell_peaks.h.
 */

#include <gtest/gtest.h>

#include <complex>
#include <cstddef>
#include <vector>

#include "dsp/cell_peaks.h"

namespace {

using cf = std::complex<float>;

TEST(CellPeaks, PicksTheLargestMagnitudeOfEachCell) {
  const std::vector<cf> values{{1, 0}, {-3, 0},   {0, 2},
                               {1, 1}, {0.5F, 0}, {0, -0.5F}};
  const std::vector<std::size_t> offsets{0, 2, 3, 6};
  std::vector<cf> out(3);
  dsp::cell_peaks(values, offsets, out);
  EXPECT_EQ(out[0], cf(-3, 0));
  EXPECT_EQ(out[1], cf(0, 2));
  EXPECT_EQ(out[2], cf(1, 1));
}

TEST(CellPeaks, KeepsTheFirstOfEqualMagnitudes) {
  const std::vector<cf> values{{0, 3}, {3, 0}, {-3, 0}};
  const std::vector<std::size_t> offsets{0, 3};
  std::vector<cf> out(1);
  dsp::cell_peaks(values, offsets, out);
  EXPECT_EQ(out[0], cf(0, 3));
}

TEST(CellPeaks, OnePointPerCellCopiesTheValues) {
  const std::vector<cf> values{{1, 2}, {3, 4}, {5, 6}};
  const std::vector<std::size_t> offsets{0, 1, 2, 3};
  std::vector<cf> out(3);
  dsp::cell_peaks(values, offsets, out);
  EXPECT_EQ(out, values);
}

TEST(CellPeaks, IndicesNameTheChosenFinePoints) {
  const std::vector<cf> values{{1, 0}, {-3, 0},   {0, 2},
                               {1, 1}, {0.5F, 0}, {0, -0.5F}};
  const std::vector<std::size_t> offsets{0, 2, 3, 6};
  std::vector<cf> out(3);
  std::vector<cf> plain(3);
  std::vector<std::size_t> indices(3);
  dsp::cell_peaks(values, offsets, out, indices);
  dsp::cell_peaks(values, offsets, plain);
  EXPECT_EQ(out, plain);
  EXPECT_EQ(indices, (std::vector<std::size_t>{1, 2, 3}));
}

TEST(CellPeaks, IndexOfEqualMagnitudesIsTheFirst) {
  const std::vector<cf> values{{0, 3}, {3, 0}, {-3, 0}};
  const std::vector<std::size_t> offsets{0, 3};
  std::vector<cf> out(1);
  std::vector<std::size_t> indices(1);
  dsp::cell_peaks(values, offsets, out, indices);
  EXPECT_EQ(indices[0], 0U);
}

}  // namespace
