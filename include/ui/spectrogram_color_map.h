/* Interfaz para mapas de color del espectrograma.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: #41 (FR-19): permitir intercambiar mapas perceptuales sin
 * modificar la conversión de la vista.
 */

#ifndef UI_SPECTROGRAM_COLOR_MAP_H
#define UI_SPECTROGRAM_COLOR_MAP_H

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace gui {

struct rgb_color {
  std::uint8_t red = 0;
  std::uint8_t green = 0;
  std::uint8_t blue = 0;
};

/// Maps a normalized value from the bottom to the top of a color scale.
class spectrogram_color_map {
 public:
  virtual ~spectrogram_color_map() = default;
  [[nodiscard]] virtual rgb_color color_at(double position) const noexcept = 0;
};

/// Perceptually ordered viridis color map, represented by its standard stops.
class viridis_color_map final : public spectrogram_color_map {
 public:
  [[nodiscard]] rgb_color color_at(double position) const noexcept override;
};

/// Converts a linear amplitude magnitude to dBFS, with zero mapped to -inf.
[[nodiscard]] inline double magnitude_to_dbfs(float magnitude) noexcept {
  if (!std::isfinite(magnitude) || magnitude <= 0.0f) {
    return -INFINITY;
  }
  return 20.0 * std::log10(static_cast<double>(magnitude));
}

/// Maps dBFS to [0, 1] using a configurable upper level and dynamic range.
[[nodiscard]] inline double dbfs_position(double dbfs, double upper_dbfs,
                                          double range_db) noexcept {
  if (!std::isfinite(dbfs) || !std::isfinite(upper_dbfs) ||
      !std::isfinite(range_db)) {
    return 0.0;
  }
  const double range =
      std::clamp(std::isfinite(range_db) ? range_db : 80.0, 20.0, 120.0);
  return std::clamp((dbfs - (upper_dbfs - range)) / range, 0.0, 1.0);
}

}  // namespace gui

#endif  // UI_SPECTROGRAM_COLOR_MAP_H
