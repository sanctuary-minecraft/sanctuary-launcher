// SPDX-License-Identifier: GPL-3.0-only
#include "WardrobeScene.h"

#include <QKeyEvent>
#include <QMatrix4x4>
#include <QMouseEvent>
#include <QPainter>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <vector>

namespace {
// Orthographic camera. X points right, Y down, and positive Z towards the viewer.
// A projected cuboid face is a parallelogram, so its two edge vectors give
// exact texture coordinates and depth without splitting it along a diagonal.
class ModelRenderer {
public:
    explicit ModelRenderer(QSize size)
        : image(size, QImage::Format_ARGB32_Premultiplied), depth(size.width() * size.height(), -100.f),
          scale(qMin(size.width() / 20.f, size.height() / 35.f))
    {
        image.fill(Qt::transparent);
    }

    void box(const QMatrix4x4& pose, const QImage& texture, QPoint uv, int w, int h, int d, float inflate = 0)
    {
        const auto center = pose.map(QVector3D());
        const auto x = pose.mapVector({w + 2 * inflate, 0, 0});
        const auto y = pose.mapVector({0, h + 2 * inflate, 0});
        const auto z = pose.mapVector({0, 0, d + 2 * inflate});
        const auto corner = center - (x + y + z) / 2;
        auto draw = [&](QVector3D start, QVector3D u, QVector3D v, QRect rect) {
            face(texture, rect.translated(uv), start, u, v);
        };
        draw(corner + z,     x,  y, {d, d, w, h});
        draw(corner + x,    -x,  y, {2 * d + w, d, w, h});
        draw(corner,         z,  y, {0, d, d, h});
        draw(corner + x + z,-z,  y, {d + w, d, d, h});
        draw(corner,         x,  z, {d, 0, w, d});
        draw(corner + y + z, x, -z, {d + w, 0, w, d});
    }

    QImage image;

private:
    void face(const QImage& texture, QRect uv, QVector3D origin, QVector3D u, QVector3D v)
    {
        const auto normal = QVector3D::crossProduct(u, v);
        if (normal.z() <= 0.0001f) return;
        const float k = 1.f / normal.z();
        const auto n = normal.normalized();
        const float light = qBound(.55f, .64f + .38f * n.z() - .36f * n.y() + .05f * n.x(), 1.f);
        const auto a = origin.toPointF() * scale + QPointF(image.width() * .5, image.height() * .5);
        const auto b = a + u.toPointF() * scale;
        const auto c = a + v.toPointF() * scale;
        const auto d = b + c - a;
        const int x0 = qMax(0, qFloor(std::min({a.x(), b.x(), c.x(), d.x()})));
        const int x1 = qMin(image.width(), qCeil(std::max({a.x(), b.x(), c.x(), d.x()})));
        const int y0 = qMax(0, qFloor(std::min({a.y(), b.y(), c.y(), d.y()})));
        const int y1 = qMin(image.height(), qCeil(std::max({a.y(), b.y(), c.y(), d.y()})));
        for (int y = y0; y < y1; ++y) {
            auto* row = reinterpret_cast<QRgb*>(image.scanLine(y));
            auto* buffer = depth.data() + y * image.width();
            const float dy = (y + .5f - a.y()) / scale;
            for (int x = x0; x < x1; ++x) {
                const float dx = (x + .5f - a.x()) / scale;
                const float s = (dx * v.y() - dy * v.x()) * k;
                const float t = (dy * u.x() - dx * u.y()) * k;
                if (s < 0 || s >= 1 || t < 0 || t >= 1) continue;
                const float z = origin.z() + u.z() * s + v.z() * t;
                if (z <= buffer[x]) continue;
                const QRgb texel = texture.pixel(uv.x() + int(s * uv.width()), uv.y() + int(t * uv.height()));
                const int alpha = qAlpha(texel);
                if (!alpha) continue;
                buffer[x] = z;
                const QRgb under = row[x];
                auto blend = [&](int src, int dst) { return qRound((src * light * alpha + dst * (255 - alpha)) / 255); };
                row[x] = qRgba(blend(qRed(texel), qRed(under)), blend(qGreen(texel), qGreen(under)),
                               blend(qBlue(texel), qBlue(under)), alpha + qAlpha(under) * (255 - alpha) / 255);
            }
        }
    }

    std::vector<float> depth;
    float scale;
};
}

QImage WardrobeScene::renderModel(QSize size, const QImage& skin, bool slim, const QImage& cape, float yaw, float pitch)
{
    if (skin.size() != QSize(64, 64) || size.isEmpty()) return {};
    ModelRenderer model(size);
    QMatrix4x4 camera;
    camera.rotate(-pitch, 1, 0, 0);
    camera.rotate(std::fmod(yaw, 360.f), 0, 1, 0);

    // Limb pivots and texture offsets are in Java skin pixels. Draw the solid
    // body before the enlarged hat, jacket, sleeves and trouser layers.
    for (bool outer : {false, true}) {
        auto body = camera;
        body.translate(0, -2, 0);
        model.box(body, skin, {16, outer ? 32 : 16}, 8, 12, 4, outer ? .25f : 0);
        auto head = camera;
        head.translate(0, -12, 0);
        model.box(head, skin, {outer ? 32 : 0, 0}, 8, 8, 8, outer ? .5f : 0);
        for (int side : {-1, 1}) {
            const bool left = side > 0;
            const int width = slim ? 3 : 4;
            auto arm = camera;
            arm.translate(side * (4 + width * .5f), -6, 0);
            arm.rotate(-side * 4.f, 0, 0, 1);
            arm.rotate(side * 3.f, 1, 0, 0);
            arm.translate(0, 4, 0);
            const QPoint sleeve = left ? QPoint(outer ? 48 : 32, 48) : QPoint(40, outer ? 32 : 16);
            model.box(arm, skin, sleeve, width, 12, 4, outer ? .25f : 0);
            auto leg = camera;
            leg.translate(side * 2, 4, 0);
            leg.rotate(-side * 3.f, 1, 0, 0);
            leg.translate(0, 6, 0);
            const QPoint trouser = left ? QPoint(outer ? 0 : 16, 48) : QPoint(0, outer ? 32 : 16);
            model.box(leg, skin, trouser, 4, 12, 4, outer ? .25f : 0);
        }
    }
    if (cape.size() == QSize(64, 32)) {
        auto cloak = camera;
        cloak.translate(0, -8, -2.35f);
        cloak.rotate(-10.8f, 1, 0, 0);
        cloak.rotate(180, 0, 1, 0);
        cloak.translate(0, 8, .5f);
        model.box(cloak, cape, {0, 0}, 10, 16, 1);
    }
    return model.image;
}

WardrobeScene::WardrobeScene(QWidget* parent) : QWidget(parent)
{
    setObjectName("wardrobeScene");
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::OpenHandCursor);
    setMinimumSize(218, 228);
}

void WardrobeScene::display(const QImage& skin, bool slim, const QImage& cape)
{
    if (skin.cacheKey() == m_skin.cacheKey() && m_slim == slim && cape.cacheKey() == m_cape.cacheKey()) return;
    m_skin = skin;
    m_slim = slim;
    m_cape = cape;
    m_frame = {};
    update();
}

void WardrobeScene::orient(float yaw, float pitch)
{
    m_yaw = std::fmod(yaw, 360.f);
    if (m_yaw < 0) m_yaw += 360;
    m_pitch = qBound(-80.f, pitch, 80.f);
    m_frame = {};
    update();
}

void WardrobeScene::resetView()
{
    orient(24, 9);
}

void WardrobeScene::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) return QWidget::mousePressEvent(event);
    m_last = event->position();
    setCursor(Qt::ClosedHandCursor);
}

void WardrobeScene::mouseMoveEvent(QMouseEvent* event)
{
    if (!(event->buttons() & Qt::LeftButton)) return QWidget::mouseMoveEvent(event);
    const auto delta = event->position() - m_last;
    m_last = event->position();
    orient(m_yaw + delta.x() * 360 / width(), m_pitch + delta.y() * 180 / height());
}

void WardrobeScene::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) setCursor(Qt::OpenHandCursor);
    QWidget::mouseReleaseEvent(event);
}

void WardrobeScene::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) resetView();
    else QWidget::mouseDoubleClickEvent(event);
}

void WardrobeScene::keyPressEvent(QKeyEvent* event)
{
    switch (event->key()) {
        case Qt::Key_Left: orient(m_yaw - 15, m_pitch); break;
        case Qt::Key_Right: orient(m_yaw + 15, m_pitch); break;
        case Qt::Key_Up: orient(m_yaw, m_pitch - 10); break;
        case Qt::Key_Down: orient(m_yaw, m_pitch + 10); break;
        case Qt::Key_Home: resetView(); break;
        default: QWidget::keyPressEvent(event);
    }
}

void WardrobeScene::paintEvent(QPaintEvent*)
{
    if (m_skin.isNull()) return;
    const auto ratio = devicePixelRatioF();
    const auto pixels = size() * ratio;
    if (m_frame.size() != pixels) {
        const int samples = ratio < 1.5 ? 2 : 1;
        m_frame = renderModel(pixels * samples, m_skin, m_slim, m_cape, m_yaw, m_pitch);
        if (samples > 1) m_frame = m_frame.scaled(pixels, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        m_frame.setDevicePixelRatio(ratio);
    }
    QPainter painter(this);
    painter.drawImage(QPoint(), m_frame);
}
