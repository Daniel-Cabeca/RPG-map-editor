#ifndef LAYER_H
#define LAYER_H

#include <QImage>
#include <QPainter>
#include <QPen>
#include <QPoint>
#include <QString>
#include "layerType.h"

enum class StrokeShape {
    Round,
    Square,
    Diamond
};

class Layer {
    /* Abstract class for layers */

    public:
        Layer();
        Layer(int id_, const QString& name_, int w, int h);
        virtual ~Layer() = default;

        // Getters 
        int getId() const { return id; }
        QString getName() const { return name; }
        bool isVisible() const { return visibility; }
        QImage& getImage() { return image; }
        const QImage& getImage() const { return image; }
        LayerType getType() const;

        // Setters
        void setName(QString newName) { name = newName; }
        void toggleVisibility() { visibility = !visibility; }
        void setImage(const QImage &newImage) { image = newImage;}

        // Offset de rendu (décalage visuel uniquement, ne modifie pas les données)
        QPoint getOffset() const { return m_offset; }
        void setOffset(const QPoint& offset) { m_offset = offset; }
        void moveOffset(const QPoint& delta)  { m_offset += delta; }
        void resetOffset()                    { m_offset = {0, 0}; }

        // Lock
        bool isLocked() const { return m_lockedByUserId != -1; }
        int lockedByUserId() const { return m_lockedByUserId; }
        const QString& lockedByUsername() const { return m_lockedByUsername; }
 
        void lock(int userId, const QString& username) {
            m_lockedByUserId   = userId;
            m_lockedByUsername = username;
        }
        void unlock() {
            m_lockedByUserId   = -1;
            m_lockedByUsername.clear();
        }

        virtual void dessiner(const QPoint &point, const QPoint &arrivee, const QPen &pen, StrokeShape shape = StrokeShape::Round);
        virtual void supprimer(const QPoint &point, const QPoint &arrivee, float taille, StrokeShape shape = StrokeShape::Round);
        virtual void fill(QPoint startPoint, QColor newColor);

    protected:
        int id = 0;
        QString name;
        bool visibility = true;
        QImage image;
        QPoint m_offset = {0, 0};  // décalage visuel de rendu

        int     m_lockedByUserId   = -1;   // -1 = déverrouillé
        QString m_lockedByUsername;

    };
#endif // Layer_H
