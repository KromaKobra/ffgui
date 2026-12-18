#pragma once

#include <QPainter>
#include <QQuickPaintedItem>

class FrameView : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool stretch MEMBER m_stretch NOTIFY targetChanged)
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
        if (m_frame.isNull()) return;
        painter->setRenderHint(QPainter::SmoothPixmapTransform);
        // Keep the previous image proportional during a size-changing render.
        const auto size = m_stretch ? m_target.size() : QSizeF(m_frame.size()).scaled(m_target.size(), Qt::KeepAspectRatio);
        QRectF bounds(QPointF(), size);
        bounds.moveCenter(m_target.center());
        painter->drawImage(bounds, m_frame);
    }

signals:
    void frameChanged();
    void targetChanged();

private:
    bool m_stretch = false;
    QImage m_frame;
    QRectF m_target;
};
