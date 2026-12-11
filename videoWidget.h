
#ifndef TESTTOOL_VIDEOWIGET_H
#define TESTTOOL_VIDEOWIGET_H

#pragma once

#include <QImage>
#include <QWidget>

class VideoWidget : public QWidget {
public:
    explicit VideoWidget(QWidget* parent = nullptr);

    void setFrame(const QImage& frame);
    void clearFrame();

    QImage currentFrame() const;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QImage m_frame;
};

#endif  // TESTTOOL_VIDEOWIGET_H
