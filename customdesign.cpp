#include "customdesign.h"

#include <QPainter>
#include <QVariantAnimation>
#include <QEasingCurve>

ToggleSwitch::ToggleSwitch(QWidget* parent)
    : QAbstractButton(parent),
      m_animation(new QVariantAnimation(this))
{
    setCheckable(true);
    setFixedSize(54, 30);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);

    m_animation->setDuration(160);
    m_animation->setEasingCurve(QEasingCurve::InOutCubic);

    connect(
        m_animation, &QVariantAnimation::valueChanged,
        this, [this](const QVariant& value) {
            m_position = value.toReal();
            update();
        });

    connect(
        this, &QAbstractButton::toggled,
        this, [this](bool checked) {
            m_animation->stop();

            const qreal target = checked ? 1.0 : 0.0;

            if (!isVisible()) {
                m_position = target;
                update();
                return;
            }

            m_animation->setStartValue(m_position);
            m_animation->setEndValue(target);
            m_animation->start();
        });
}

void ToggleSwitch::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const QRectF track(
        2, 2, width() - 4, height() - 4);

    QColor trackColor = isChecked()
        ? QColor("#356A9A")
        : QColor("#B8C2CF");

    if (!isEnabled())
        trackColor = QColor("#D8DFE8");

    painter.setPen(Qt::NoPen);
    painter.setBrush(trackColor);

    painter.drawRoundedRect(
        track, track.height() / 2, track.height() / 2);

    constexpr qreal gap = 3.0;

    const qreal diameter = track.height() - gap * 2;
    const qreal travel =
        track.width() - gap * 2 - diameter;

    const qreal x =
        track.left() + gap + travel * m_position;

    const qreal y = track.top() + gap;

    painter.setBrush(
        isEnabled() ? QColor("#FFFFFF")
                    : QColor("#F0F2F5"));

    painter.drawEllipse(
        QRectF(x, y, diameter, diameter));

    if (hasFocus()) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(
            QPen(QColor("#254F77"), 1, Qt::DashLine));

        painter.drawRoundedRect(
            QRectF(0.5, 0.5, width() - 1, height() - 1),
            height() / 2.0,
            height() / 2.0);
    }
}