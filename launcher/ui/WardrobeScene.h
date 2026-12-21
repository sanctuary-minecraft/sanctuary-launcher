// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QImage>
#include <QWidget>

class WardrobeScene final : public QWidget {
    Q_OBJECT
public:
    explicit WardrobeScene(QWidget* parent = nullptr);
    void display(const QImage& skin, bool slim, const QImage& cape);
    static QImage renderModel(QSize size, const QImage& skin, bool slim, const QImage& cape = {},
                              float yaw = 24, float pitch = 9);
    float yaw() const { return m_yaw; }
    float pitch() const { return m_pitch; }
    void resetView();
protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
private:
    void orient(float yaw, float pitch);
    QImage m_skin, m_cape, m_frame;
    bool m_slim = false;
    float m_yaw = 24, m_pitch = 9;
    QPointF m_last;
};
