/* Implementación del mapa de color viridis para el espectrograma.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: #41 (FR-19): asignar colores perceptualmente ordenados a los
 * niveles normalizados en dBFS.
 */

#include "ui/spectrogram_color_map.h"

#include <array>
#include <cmath>

namespace gui {
namespace {

constexpr std::array<rgb_color, 9> VIRIDIS{{
    {68, 1, 84},
    {71, 44, 122},
    {59, 81, 139},
    {44, 113, 142},
    {33, 144, 141},
    {39, 173, 129},
    {92, 200, 99},
    {170, 220, 50},
    {253, 231, 37},
}};

std::uint8_t interpolate(std::uint8_t from, std::uint8_t to,
                         double fraction) noexcept {
  return static_cast<std::uint8_t>(std::lround(
      static_cast<double>(from) + fraction * (static_cast<double>(to) - from)));
}

}  // namespace

rgb_color viridis_color_map::color_at(double position) const noexcept {
  const double value =
      std::isfinite(position) ? std::clamp(position, 0.0, 1.0) : 0.0;
  const double scaled = value * static_cast<double>(VIRIDIS.size() - 1);
  const std::size_t index = static_cast<std::size_t>(scaled);
  if (index >= VIRIDIS.size() - 1) {
    return VIRIDIS.back();
  }
  const double fraction = scaled - static_cast<double>(index);
  return {interpolate(VIRIDIS[index].red, VIRIDIS[index + 1].red, fraction),
          interpolate(VIRIDIS[index].green, VIRIDIS[index + 1].green, fraction),
          interpolate(VIRIDIS[index].blue, VIRIDIS[index + 1].blue, fraction)};
}

}  // namespace gui
