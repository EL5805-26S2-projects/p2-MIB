/* Controles de la cantidad y de la vista de frecuencia del analizador.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #28 (M2-07), ver include/ui/spectrum_frequency_controls.h.
 */

/**
 * @file spectrum_frequency_controls.cpp
 * @brief Implementation of the analyzer's quantity and view controls.
 */

#include "ui/spectrum_frequency_controls.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStandardItemModel>

#include "app/frequency_navigation.h"

namespace gui {

namespace {

/// The quantities, in the order of the combo box.
constexpr instruments::spectrum_quantity QUANTITIES[] = {
    instruments::spectrum_quantity::input,
    instruments::spectrum_quantity::output,
    instruments::spectrum_quantity::both,
    instruments::spectrum_quantity::response};

int quantity_index(instruments::spectrum_quantity q) {
  for (int i = 0; i < 4; ++i) {
    if (QUANTITIES[i] == q) {
      return i;
    }
  }
  return 0;
}

QDoubleSpinBox* frequency_box(double sample_rate, QWidget* parent) {
  auto* box = new QDoubleSpinBox(parent);
  box->setRange(0.0, sample_rate / 2.0);
  box->setDecimals(1);
  box->setSuffix(QStringLiteral(" Hz"));
  box->setStepType(QAbstractSpinBox::AdaptiveDecimalStepType);
  // valueChanged only when the user finishes, not on every keystroke.
  box->setKeyboardTracking(false);
  return box;
}

}  // namespace

spectrum_frequency_controls::spectrum_frequency_controls(double sample_rate,
                                                         QWidget* parent)
    : QGroupBox(tr("Cantidad y vista"), parent) {
  auto* form = new QFormLayout(this);

  quantity_ = new QComboBox(this);
  quantity_->addItem(tr("X(ω), canal A"));
  quantity_->addItem(tr("Y(ω), canal B"));
  quantity_->addItem(tr("X(ω) y Y(ω)"));
  quantity_->addItem(tr("H(ω) = Y/X (con M3)"));
  // H needs milestone M3 (FR-11): offered, but disabled until then.
  if (auto* model = qobject_cast<QStandardItemModel*>(quantity_->model())) {
    model->item(quantity_index(instruments::spectrum_quantity::response))
        ->setEnabled(false);
  }
  form->addRow(tr("Cantidad"), quantity_);

  low_ = frequency_box(sample_rate, this);
  high_ = frequency_box(sample_rate, this);
  form->addRow(tr("F1"), low_);
  form->addRow(tr("F2"), high_);

  axis_ = new QComboBox(this);
  axis_->addItem(tr("Lineal"));
  axis_->addItem(tr("Logarítmico"));
  form->addRow(tr("Eje"), axis_);

  auto* buttons = new QHBoxLayout;
  zoom_in_ = new QPushButton(tr("Ampliar"), this);
  zoom_out_ = new QPushButton(tr("Reducir"), this);
  left_ = new QPushButton(QStringLiteral("◀"), this);
  right_ = new QPushButton(QStringLiteral("▶"), this);
  left_->setToolTip(tr("Desplazar una división hacia frecuencias bajas"));
  right_->setToolTip(tr("Desplazar una división hacia frecuencias altas"));
  for (auto* b : {zoom_in_, zoom_out_, left_, right_}) {
    buttons->addWidget(b);
  }
  form->addRow(buttons);

  connect(quantity_, &QComboBox::currentIndexChanged, this,
          [this] { notify(); });
  connect(low_, &QDoubleSpinBox::valueChanged, this, [this] { notify(); });
  connect(high_, &QDoubleSpinBox::valueChanged, this, [this] { notify(); });
  connect(axis_, &QComboBox::currentIndexChanged, this, [this] { notify(); });
  connect(zoom_in_, &QPushButton::clicked, this,
          [this] { emit zoom_requested(1.0 / app::ZOOM_FACTOR); });
  connect(zoom_out_, &QPushButton::clicked, this,
          [this] { emit zoom_requested(app::ZOOM_FACTOR); });
  connect(left_, &QPushButton::clicked, this,
          [this] { emit pan_requested(-1.0); });
  connect(right_, &QPushButton::clicked, this,
          [this] { emit pan_requested(1.0); });
}

void spectrum_frequency_controls::set_settings(
    const instruments::spectrum_settings& settings) {
  shown_ = settings;
  const QSignalBlocker b1(quantity_);
  const QSignalBlocker b2(low_);
  const QSignalBlocker b3(high_);
  const QSignalBlocker b4(axis_);
  quantity_->setCurrentIndex(quantity_index(settings.quantity));
  low_->setValue(settings.low_frequency);
  high_->setValue(settings.high_frequency);
  axis_->setCurrentIndex(
      settings.axis == instruments::frequency_axis::logarithmic ? 1 : 0);
}

void spectrum_frequency_controls::notify() {
  instruments::spectrum_settings s = shown_;
  s.quantity = QUANTITIES[quantity_->currentIndex()];
  s.low_frequency = low_->value();
  s.high_frequency = high_->value();
  s.axis = axis_->currentIndex() == 1 ? instruments::frequency_axis::logarithmic
                                      : instruments::frequency_axis::linear;
  emit settings_changed(s);
}

}  // namespace gui
