#include "videoWidget.h"

#include <QPainter>
#include <QSizePolicy>

VideoWidget::VideoWidget(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumSize(160, 90);

    // paintEvent에서 전체 영역을 그릴 예정 (불투명한 위젯으로 설정)
    setAttribute(Qt::WA_OpaquePaintEvent);
}
void VideoWidget::setFrame(const QImage& frame) {
    m_frame = frame;
    update();
}

void VideoWidget::clearFrame() {
    m_frame = QImage();
    update();
}
QImage VideoWidget::currentFrame() const {
    return m_frame;
}

void VideoWidget::paintEvent(QPaintEvent* event) {
    QPainter painter(this);
    painter.fillRect(rect(), Qt::black);

    if (m_frame.isNull()) return;

    // 원본 이미지 크기
    QSize displaySize = m_frame.size();
    // size()는  위젯 크기
    displaySize.scale(size(), Qt::KeepAspectRatio);

    // Draw 할 영역 생성
    QRect displayRect(QPoint(0, 0), displaySize);
    displayRect.moveCenter(rect().center());

    painter.drawImage(displayRect, m_frame);
}
