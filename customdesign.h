#ifndef CUSTOMDESIGN_H
#define CUSTOMDESIGN_H

#include <QAbstractButton>

class QVariantAnimation;

class ToggleSwitch : public QAbstractButton
{
public:
    explicit ToggleSwitch(QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QVariantAnimation* m_animation;
    qreal m_position = 0.0;
};

#endif
