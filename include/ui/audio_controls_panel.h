/* Panel único de configuración de fuente y ruta de audio del canal B.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: reunir la fuente y las etapas bajo Audio Controls.
 */

#ifndef UI_AUDIO_CONTROLS_PANEL_H
#define UI_AUDIO_CONTROLS_PANEL_H

#include <QWidget>
#include <cstddef>
#include <memory>
#include <string>

#include "app/pausable_audio_source.h"
#include "dsp/smoothed_delay.h"
#include "dsp/smoothed_equalizer.h"
#include "dsp/smoothed_hum_filter.h"
#include "dsp/smoothed_volume.h"

class QEvent;
class QObject;
class QLineEdit;
class QLabel;
class QPushButton;
class QRadioButton;
class QSlider;

namespace gui {

class audio_controls_panel final : public QWidget {
 public:
  audio_controls_panel(std::shared_ptr<app::pausable_audio_source> source,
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
  void update_file_metadata(const std::string& path);
  void update_playback_position();
  void set_file_mode(bool enabled);
  void toggle_pause(bool paused);

  std::shared_ptr<app::pausable_audio_source> source_;
  std::shared_ptr<dsp::smoothed_hum_filter> hum_;
  std::shared_ptr<dsp::smoothed_equalizer> equalizer_;
  std::shared_ptr<dsp::smoothed_volume> volume_;
  std::shared_ptr<dsp::smoothed_delay> delay_;
  QLineEdit* file_path_{nullptr};
  QRadioButton* mic_radio_{nullptr};
  QRadioButton* file_radio_{nullptr};
  QPushButton* pause_button_{nullptr};
  QSlider* playback_slider_{nullptr};
  QLabel* playback_time_{nullptr};
  QString displayed_file_;
  std::string metadata_path_;
  std::size_t duration_seconds_{0};
  std::size_t frame_baseline_{0};
};

}  // namespace gui

#endif  // UI_AUDIO_CONTROLS_PANEL_H
