/* Panel único de configuración de fuente y ruta de audio del canal B.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: reunir la fuente y las etapas bajo Audio Controls.
 */

#ifndef UI_AUDIO_CONTROLS_PANEL_H
#define UI_AUDIO_CONTROLS_PANEL_H

#include <QWidget>
#include <memory>
#include <string>

#include "core/audio_source.h"
#include "dsp/smoothed_delay.h"
#include "dsp/smoothed_equalizer.h"
#include "dsp/smoothed_hum_filter.h"
#include "dsp/smoothed_volume.h"

class QEvent;
class QObject;
class QLineEdit;
class QRadioButton;

namespace gui {

class audio_controls_panel final : public QWidget {
 public:
  audio_controls_panel(std::shared_ptr<dsp::routed_audio_source<float>> source,
                       std::shared_ptr<dsp::smoothed_hum_filter> hum,
                       std::shared_ptr<dsp::smoothed_equalizer> equalizer,
                       std::shared_ptr<dsp::smoothed_volume> volume,
                       std::shared_ptr<dsp::smoothed_delay> delay,
                       QWidget* parent = nullptr);

  void set_file_path(const std::string& path);
  void update_current_file_display();

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  void enqueue_path(int mode);

  std::shared_ptr<dsp::routed_audio_source<float>> source_;
  std::shared_ptr<dsp::smoothed_hum_filter> hum_;
  std::shared_ptr<dsp::smoothed_equalizer> equalizer_;
  std::shared_ptr<dsp::smoothed_volume> volume_;
  std::shared_ptr<dsp::smoothed_delay> delay_;
  QLineEdit* file_path_{nullptr};
  QRadioButton* file_radio_{nullptr};
  QString displayed_file_;
};

}  // namespace gui

#endif  // UI_AUDIO_CONTROLS_PANEL_H
