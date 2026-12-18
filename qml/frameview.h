#pragma once

#include <QPainter>
#include <QQuickPaintedItem>

class FrameView : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QImage frame READ frame WRITE setFrame NOTIFY frameChanged)
    Q_PROPERTY(QRectF target MEMBER m_target NOTIFY targetChanged)

public:
    FrameView() { connect(this, &FrameView::targetChanged, this, [this] { update(); }); }
    QImage frame() const { return m_frame; }
    void setFrame(const QImage &frame)
    {
        if (m_frame.cacheKey() == frame.cacheKey())
            return;
        m_frame = frame;
        update();
        emit frameChanged();
    }
    void paint(QPainter *painter) override
    {
        painter->setRenderHint(QPainter::SmoothPixmapTransform);
        // Keep the previous image proportional during a size-changing render.
        const auto size = QSizeF(m_frame.size()).scaled(m_target.size(), Qt::KeepAspectRatio);
        QRectF bounds(QPointF(), size);
        bounds.moveCenter(m_target.center());
        painter->drawImage(bounds, m_frame);
    }
    Q_INVOKABLE QString sample(qreal x, qreal y) const
    {
        const QPoint pixel(qFloor(x * m_frame.width()), qFloor(y * m_frame.height()));
        return m_frame.valid(pixel) ? m_frame.pixelColor(pixel).name().toUpper() : QString();
    }

signals:
    void frameChanged();
    void targetChanged();

private:
    QImage m_frame;
    QRectF m_target;
};
