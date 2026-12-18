#pragma once

#include <QImage>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGTexture>

// Draws an image with the GPU. A new frame uploads one texture. Moving or zooming uploads nothing.
class FrameView : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool stretch MEMBER m_stretch NOTIFY targetChanged)
    Q_PROPERTY(QImage frame READ frame WRITE setFrame NOTIFY frameChanged)
    Q_PROPERTY(QRectF target MEMBER m_target NOTIFY targetChanged)

public:
    FrameView()
    {
        setFlag(ItemHasContents);
        connect(this, &FrameView::targetChanged, this, [this] { update(); });
    }
    QImage frame() const { return m_frame; }
    void setFrame(const QImage &frame)
    {
        if (m_frame.cacheKey() == frame.cacheKey())
            return;
        m_frame = frame;
        m_changed = true;
        update();
        emit frameChanged();
    }

signals:
    void frameChanged();
    void targetChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override
    {
        auto *node = static_cast<QSGImageNode *>(old);
        // Keep the previous image proportional during a size-changing render.
        const auto size = m_stretch ? m_target.size() : QSizeF(m_frame.size()).scaled(m_target.size(), Qt::KeepAspectRatio);
        if (m_frame.isNull() || size.isEmpty()) {
            delete node;
            return nullptr;
        }
        // Mipmaps keep a large still smooth when it is shown much smaller.
        const bool shrunk = m_frame.width() > 1.5 * size.width() * window()->effectiveDevicePixelRatio();
        if (!node || m_changed || shrunk != m_shrunk) {
            if (!node) {
                node = window()->createImageNode();
                node->setOwnsTexture(true);
                node->setFiltering(QSGTexture::Linear);
            }
            // No GPU takes textures of any size, but every desktop one takes this.
            constexpr int limit = 16384;
            const bool huge = m_frame.width() > limit || m_frame.height() > limit;
            node->setTexture(window()->createTextureFromImage(
                huge ? m_frame.scaled(limit, limit, Qt::KeepAspectRatio, Qt::SmoothTransformation) : m_frame,
                shrunk ? QQuickWindow::TextureHasMipmaps : QQuickWindow::CreateTextureOptions()));
            node->setMipmapFiltering(shrunk ? QSGTexture::Linear : QSGTexture::None);
            m_changed = false;
            m_shrunk = shrunk;
        }
        QRectF bounds(QPointF(), size);
        bounds.moveCenter(m_target.center());
        node->setRect(bounds);
        return node;
    }

private:
    bool m_stretch = false;
    bool m_changed = false;
    bool m_shrunk = false;
    QImage m_frame;
    QRectF m_target;
};
