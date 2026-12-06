/* Pruebas de la pestaña de controles del canal B.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: comprobar controles visibles y que operan sobre las etapas inyectadas.
 */

#include <gtest/gtest.h>
#include <sndfile.h>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QSlider>
#include <array>
#include <filesystem>
#include <memory>
#include <string>

#include "ui/audio_controls_panel.h"

TEST(AudioControlsPanelTest, ExposesAndUpdatesEveryProcessingStage) {
  int argc = 1;
  char program[] = "test_audio_controls_panel";
  char* argv[] = {program, nullptr};
  QApplication application(argc, argv);

  auto source = std::make_shared<app::pausable_audio_source>(
      std::make_shared<dsp::routed_audio_source<float>>());
  auto hum = std::make_shared<dsp::smoothed_hum_filter>();
  auto equalizer = std::make_shared<dsp::smoothed_equalizer>();
  auto volume = std::make_shared<dsp::smoothed_volume>();
  auto delay = std::make_shared<dsp::smoothed_delay>();
  gui::audio_controls_panel panel(source, hum, equalizer, volume, delay);

  EXPECT_EQ(panel.findChild<QCheckBox*>("humEnabled")->text(),
            QString("Remove Mains Hum"));
  EXPECT_EQ(panel.findChild<QSlider*>("eqBand9")->minimum(), -20);
  EXPECT_EQ(panel.findChild<QSlider*>("eqBand9")->maximum(), 20);
  EXPECT_EQ(panel.findChild<QLabel*>("notchWidthValue")->text(), "2 Hz");
  EXPECT_EQ(panel.findChild<QSlider*>("delayMilliseconds")->value(), 250);
  EXPECT_EQ(panel.findChild<QLabel*>("delayAlphaValue")->text(), "0.50");
  auto* pause = panel.findChild<QPushButton*>("pauseAudioButton");
  EXPECT_FALSE(pause->isEnabled());
  panel.findChild<QRadioButton*>("fileRadio")->setChecked(true);
  EXPECT_TRUE(pause->isEnabled());
  pause->setChecked(true);
  EXPECT_TRUE(source->paused());
  EXPECT_EQ(pause->text(), "Resume");
  panel.findChild<QPushButton*>("stopAudioButton")->click();
  EXPECT_FALSE(source->file_mode());
  EXPECT_FALSE(source->paused());
  EXPECT_TRUE(panel.findChild<QRadioButton*>("micRadio")->isChecked());

  panel.findChild<QCheckBox*>("humEnabled")->setChecked(true);
  panel.findChild<QComboBox*>("mainsFrequency")->setCurrentIndex(1);
  panel.findChild<QSlider*>("notchWidth")->setValue(4);
  panel.findChild<QCheckBox*>("equalizerEnabled")->setChecked(true);
  panel.findChild<QSlider*>("eqBand0")->setValue(6);
  panel.findChild<QSlider*>("volumeSlider")->setValue(-3);
  panel.findChild<QCheckBox*>("delayEnabled")->setChecked(true);
  panel.findChild<QComboBox*>("delayMode")->setCurrentIndex(1);
  panel.findChild<QSlider*>("delayMilliseconds")->setValue(500);
  panel.findChild<QSlider*>("delayAlpha")->setValue(75);

  EXPECT_TRUE(hum->is_enabled());
  EXPECT_TRUE(equalizer->is_enabled());
  EXPECT_TRUE(volume->is_enabled());
  EXPECT_TRUE(delay->is_enabled());
  EXPECT_FLOAT_EQ(equalizer->get_band_gain_db(0), 6.0F);
  EXPECT_EQ(panel.findChild<QLabel*>("volumeValueLabel")->text(), "-3.0 dB");
  EXPECT_EQ(panel.findChild<QLabel*>("delayValue")->text(), "500 ms");
  EXPECT_EQ(panel.findChild<QLabel*>("delayAlphaValue")->text(), "0.75");

  const auto path = std::filesystem::temp_directory_path() /
                    "p2_audio_controls_progress_test.wav";
  SF_INFO info{};
  info.samplerate = 8000;
  info.channels = 1;
  info.format = SF_FORMAT_WAV | SF_FORMAT_PCM_16;
  SNDFILE* file = sf_open(path.c_str(), SFM_WRITE, &info);
  ASSERT_NE(file, nullptr);
  std::array<float, 16000> samples{};
  const sf_count_t written =
      sf_writef_float(file, samples.data(), samples.size());
  sf_close(file);
  ASSERT_EQ(written, static_cast<sf_count_t>(samples.size()));
  panel.set_file_path(path.string());
  EXPECT_EQ(panel.findChild<QSlider*>("audioPlaybackProgress")->maximum(), 2);
  EXPECT_EQ(panel.findChild<QLabel*>("audioPlaybackTime")->text(),
            QString("0:00 / 0:02 · Remaining 0:02"));
  std::filesystem::remove(path);
}
