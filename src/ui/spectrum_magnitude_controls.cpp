/* Controles de la escala de magnitud del analizador.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #27 (M2-06), ver include/ui/spectrum_magnitude_controls.h.
 *
 * Modificación: unidades de H.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #34 (M3-04, FR-13): con la cantidad H la referencia y el
 * borde superior se rotulan como ganancia (dB y veces).
 *
 * Modificación: rango de la fase visible bajo el pico.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: el usuario elige entre 20, 40, 60 y 80 dB bajo el pico cuánto
 * de la fase se dibuja (40 dB por defecto), ver app::phase_display.
 */

/**
 * @file spectrum_magnitude_controls.cpp
 * @brief Implementation of the analyzer's vertical scale controls.
 */

#include "ui/spectrum_magnitude_controls.h"

#include <QAbstractSpinBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QPushButton>
#include <QSignalBlocker>
#include <string_view>

#include "app/phase_display.h"
#include "ui/scale_selector.h"

namespace gui {

namespace {

/// Range of the reference level, in dBFS (dB for H).
constexpr double MIN_REFERENCE_DB = -200.0;
constexpr double MAX_REFERENCE_DB = 60.0;
/// Range of the upper edge in linear scale (FS, or gain for H).
constexpr double MIN_LINEAR_TOP = 1e-6;
constexpr double MAX_LINEAR_TOP = 1000.0;

QString db_per_division_text(double v) {
  return QString::number(v, 'g', 3) + QStringLiteral(" dB/div");
}

}  // namespace

spectrum_magnitude_controls::spectrum_magnitude_controls(QWidget* parent)
    : QGroupBox(tr("Magnitud"), parent) {
  auto* form = new QFormLayout(this);

  units_ = new QComboBox(this);
  units_->addItem(tr("dB"));
  units_->addItem(tr("Lineal"));
  form->addRow(tr("Escala"), units_);

  reference_ = new QDoubleSpinBox(this);
  reference_->setRange(MIN_REFERENCE_DB, MAX_REFERENCE_DB);
  reference_->setDecimals(1);
  reference_->setSingleStep(1.0);
  reference_->setSuffix(tr(" dBFS"));
  form->addRow(tr("Referencia"), reference_);

  db_per_division_ =
      new scale_selector(app::db_scales(), db_per_division_text, this);
  form->addRow(tr("Escala vertical"), db_per_division_);

  linear_top_ = new QDoubleSpinBox(this);
  linear_top_->setRange(MIN_LINEAR_TOP, MAX_LINEAR_TOP);
  linear_top_->setDecimals(6);
  linear_top_->setStepType(QAbstractSpinBox::AdaptiveDecimalStepType);
  linear_top_->setSuffix(tr(" FS"));
  form->addRow(tr("Borde superior"), linear_top_);

  autoscale_ = new QPushButton(tr("Autoescala"), this);
  form->addRow(autoscale_);

  phase_range_ = new QComboBox(this);
  for (const double range : app::PHASE_RANGES_DB) {
    phase_range_->addItem(tr("%1 dB bajo el pico").arg(range), range);
  }
  phase_range_->setCurrentIndex(
      phase_range_->findData(app::DEFAULT_PHASE_RANGE_DB));
  phase_range_->setToolTip(
      tr("La fase de los puntos más débiles es ruido y no se dibuja"));
  form->addRow(tr("Fase visible"), phase_range_);

  connect(units_, &QComboBox::currentIndexChanged, this, [this] { notify(); });
  connect(reference_, &QDoubleSpinBox::valueChanged, this,
          [this] { notify(); });
  connect(db_per_division_, &QComboBox::currentIndexChanged, this,
          [this] { notify(); });
  connect(linear_top_, &QDoubleSpinBox::valueChanged, this,
          [this] { notify(); });
  connect(autoscale_, &QPushButton::clicked, this,
          &spectrum_magnitude_controls::autoscale_requested);
  connect(phase_range_, &QComboBox::currentIndexChanged, this, [this] {
    emit phase_range_changed(phase_range_->currentData().toDouble());
  });

  set_scale(app::magnitude_scale{});
}

/// @details The suffixes come from app::magnitude_unit(), as the display's.
void spectrum_magnitude_controls::set_quantity(
    instruments::spectrum_quantity quantity) {
  const auto suffix = [quantity](bool decibels) {
    const std::string_view unit = app::magnitude_unit(decibels, quantity);
    return QLatin1Char(' ') +
           QString::fromUtf8(unit.data(), static_cast<qsizetype>(unit.size()));
  };
  reference_->setSuffix(suffix(true));
  linear_top_->setSuffix(suffix(false));
}

void spectrum_magnitude_controls::set_scale(const app::magnitude_scale& scale) {
  const QSignalBlocker b1(units_);
  const QSignalBlocker b2(reference_);
  const QSignalBlocker b3(db_per_division_);
  const QSignalBlocker b4(linear_top_);
  units_->setCurrentIndex(scale.decibels ? 0 : 1);
  reference_->setValue(scale.reference_db);
  db_per_division_->set_value(scale.db_per_division);
  linear_top_->setValue(scale.linear_top);
  refresh_enabled();
}

app::magnitude_scale spectrum_magnitude_controls::current_scale() const {
  return {units_->currentIndex() == 0, reference_->value(),
          db_per_division_->value(), linear_top_->value()};
}

void spectrum_magnitude_controls::notify() {
  refresh_enabled();
  emit scale_changed(current_scale());
}

void spectrum_magnitude_controls::refresh_enabled() {
  const bool db = units_->currentIndex() == 0;
  reference_->setEnabled(db);
  db_per_division_->setEnabled(db);
  linear_top_->setEnabled(!db);
}

}  // namespace gui
