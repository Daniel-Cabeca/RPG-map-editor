#include "toggle_switch.h"

#include <QPaintEvent>
#include <QPainter>
#include <QPen>

ToggleSwitch::ToggleSwitch(QWidget* parent) : QAbstractButton(parent) {
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setFocusPolicy(Qt::StrongFocus);

    connect(this, &QAbstractButton::toggled, this, [this]() {
        update();
    });
}

QSize ToggleSwitch::sizeHint() const {
    return QSize(54, 30);
}

void ToggleSwitch::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    QRectF trackRect = rect().adjusted(1.0, 3.0, -1.0, -3.0);
    if (trackRect.width() < trackRect.height()) {
        trackRect.setWidth(trackRect.height());
    }

    const qreal radius = trackRect.height() / 2.0;

    QColor trackColor = isChecked() ? QColor(83, 215, 105)
                                    : QColor(45, 45, 50);
    QColor borderColor = isEnabled() ? QColor(120, 120, 120)
                                     : QColor(170, 170, 170);
    QColor knobColor = isEnabled() ? Qt::white
                                   : QColor(235, 235, 235);

    painter.setPen(Qt::NoPen);
    painter.setBrush(trackColor);
    painter.drawRoundedRect(trackRect, radius, radius);

    const qreal knobMargin = 2.0;
    const qreal knobDiameter = trackRect.height() - 2.0 * knobMargin;
    const qreal knobX = isChecked()
                            ? (trackRect.right() - knobMargin - knobDiameter)
                            : (trackRect.left() + knobMargin);

    const QRectF knobRect(knobX,
                          trackRect.top() + knobMargin,
                          knobDiameter,
                          knobDiameter);

    painter.setPen(QPen(borderColor, 1.2));
    painter.setBrush(knobColor);
    painter.drawEllipse(knobRect);

    if (hasFocus()) {
        painter.setPen(QPen(QColor(30, 120, 255), 1.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(trackRect.adjusted(-2.0, -2.0, 2.0, 2.0),
                                radius + 2.0,
                                radius + 2.0);
    }
}
