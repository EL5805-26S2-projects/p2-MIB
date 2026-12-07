/* Filas de fuente, pendiente y nivel de un disparador.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #34 (M3-04), ver include/ui/trigger_condition_form.h.  Los
 * widgets, textos y rangos se trasladaron sin cambios desde
 * src/ui/scope_controls.cpp (José Barquero).
 */

/**
 * @file trigger_condition_form.cpp
 * @brief Implementation of gui::trigger_condition_form.
 */

#include "ui/trigger_condition_form.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QObject>
#include <QSignalBlocker>
#include <utility>

namespace gui {

trigger_condition_form::trigger_condition_form(
    QFormLayout* form, QWidget* parent, std::function<void()> on_change) {
  source_ = new QComboBox(parent);
  source_->addItems({QObject::tr("A"), QObject::tr("B")});
  form->addRow(QObject::tr("Fuente"), source_);

  slope_ = new QComboBox(parent);
  slope_->addItems({QObject::tr("Subida"), QObject::tr("Bajada")});
  form->addRow(QObject::tr("Pendiente"), slope_);

  level_ = new QDoubleSpinBox(parent);
  level_->setRange(-1.0, 1.0);
  level_->setDecimals(4);
  level_->setSuffix(QObject::tr(" FS"));
  form->addRow(QObject::tr("Nivel"), level_);

  for (QComboBox* box : {source_, slope_}) {
    QObject::connect(box, &QComboBox::currentIndexChanged, parent,
                     [on_change] { on_change(); });
  }
  QObject::connect(level_, &QDoubleSpinBox::valueChanged, parent,
                   [on_change = std::move(on_change)] { on_change(); });
}

void trigger_condition_form::set_condition(
    const instruments::trigger_condition& condition) {
  const QSignalBlocker b1(source_);
  const QSignalBlocker b2(slope_);
  const QSignalBlocker b3(level_);
  source_->setCurrentIndex(
      static_cast<int>(instruments::index(condition.source)));
  slope_->setCurrentIndex(condition.edge == instruments::slope::rising ? 0 : 1);
  level_->setValue(condition.level);
}

instruments::trigger_condition trigger_condition_form::condition() const {
  instruments::trigger_condition c;
  c.source = source_->currentIndex() == 0 ? instruments::channel::a
                                          : instruments::channel::b;
  c.edge = slope_->currentIndex() == 0 ? instruments::slope::rising
                                       : instruments::slope::falling;
  c.level = static_cast<float>(level_->value());
  return c;
}

void trigger_condition_form::set_level_step(double step) {
  level_->setSingleStep(step);
}

}  // namespace gui
