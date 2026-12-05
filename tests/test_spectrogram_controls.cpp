/* Pruebas unitarias de los controles del espectrograma.
 *
 * Generado por: Codex
 * Guiado por: Mariano Mora
 * Razón guía: #42 (FR-16 a FR-20): comprobar que los controles exponen y
 * emiten cada ajuste solicitado.
 */

#include <gtest/gtest.h>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QPushButton>

#include "ui/spectrogram_controls.h"

TEST(SpectrogramControlsTest, ExposesAndEmitsEveryRequestedControl) {
  int argc = 1;
  char program[] = "test_spectrogram_controls";
  char* argv[] = {program, nullptr};
  QApplication application(argc, argv);
  gui::spectrogram_controls controls;

  instruments::spectrogram_settings initial;
  initial.visible = {true, true};
  app::spectrogram_display display;
  display.visible_seconds = 8.0;
  controls.set_settings(initial, display);
  controls.set_color_scale(0.0, 80.0);

  instruments::spectrogram_settings received;
  app::spectrogram_display received_display;
  int settings_changes = 0;
  double upper_dbfs = 0.0;
  double range_db = 0.0;
  bool running = true;
  QObject::connect(&controls, &gui::spectrogram_controls::settings_changed,
                   [&settings_changes, &received, &received_display](
                       const instruments::spectrogram_settings& settings,
                       const app::spectrogram_display& updated_display) {
                     ++settings_changes;
                     received = settings;
                     received_display = updated_display;
                   });
  QObject::connect(&controls, &gui::spectrogram_controls::color_scale_changed,
                   [&upper_dbfs, &range_db](double upper, double range) {
                     upper_dbfs = upper;
                     range_db = range;
                   });
  QObject::connect(&controls, &gui::spectrogram_controls::running_changed,
                   [&running](bool value) { running = value; });

  controls.findChild<QCheckBox*>("spectrogramChannelB")->setChecked(false);
  auto* window = controls.findChild<QDoubleSpinBox*>("spectrogramWindowMs");
  window->setValue(25.0);
  EXPECT_NEAR(
      controls.findChild<QDoubleSpinBox*>("spectrogramResolutionHz")->value(),
      140.0, 0.1);
  controls.findChild<QDoubleSpinBox*>("spectrogramResolutionHz")
      ->setValue(280.0);
  EXPECT_NEAR(window->value(), 12.5, 0.1);
  controls.findChild<QDoubleSpinBox*>("spectrogramOverlapPercent")
      ->setValue(50.0);
  EXPECT_NEAR(received.window_seconds, 0.0125, 1e-12);
  EXPECT_DOUBLE_EQ(received.overlap, 0.5);
  EXPECT_FALSE(received.visible[1]);
  EXPECT_NEAR(controls.findChild<QLabel*>("spectrogramHopMs")
                  ->text()
                  .remove(QStringLiteral(" ms"))
                  .toDouble(),
              6.25, 0.01);

  controls.findChild<QDoubleSpinBox*>("spectrogramVisibleSeconds")
      ->setValue(12.0);
  controls.findChild<QComboBox*>("spectrogramFrequencyAxis")
      ->setCurrentIndex(1);
  EXPECT_DOUBLE_EQ(received_display.visible_seconds, 12.0);
  EXPECT_EQ(received.axis, instruments::frequency_axis::logarithmic);

  controls.findChild<QDoubleSpinBox*>("spectrogramUpperDbfs")->setValue(-6.0);
  controls.findChild<QDoubleSpinBox*>("spectrogramRangeDb")->setValue(100.0);
  EXPECT_DOUBLE_EQ(upper_dbfs, -6.0);
  EXPECT_DOUBLE_EQ(range_db, 100.0);

  controls.findChild<QPushButton*>("spectrogramRunning")->setChecked(false);
  EXPECT_FALSE(running);
  EXPECT_GT(settings_changes, 0);
}
