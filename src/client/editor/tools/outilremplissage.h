#pragma once
#include "outil.h"
#include "objectLayer.h"
#include <QRect>
#include <QPoint>
#include <QMouseEvent>
#include <QPainter>
#include <QMap>

class outilremplissage : public outil
{
public:
    // Requires the sprite_loader to get the current selected objects
    outilremplissage(sprite_loader* loader = nullptr);
    virtual ~outilremplissage();

    // Mouse events delegated from your MainWindow/Canvas
    void onMousePress(const QPoint& worldPos);
    void onMouseMove(const QPoint& worldPos);
    void onMouseRelease(const QPoint& worldPos);
    
    // Renders the blue selection box AND the temporary preview
    void drawPreview(QPainter* painter);

    // Setters for the UI menu
    void setEspacement(int e);
    void setEchelle(float s);
    void setRotation(float r);
    void setSeed(int s);

    // Lifecycle actions
    void validerRemplissage(ObjectLayer& targetLayer);
    void annulerRemplissage();

    void appliquer(const QPoint &point, Layer& couche_actuelle) override;
    float getTailleCurseur() const override;
    void setTailleCurseur(float newTailleCurseur) override;
    void updateTailleCurseur(float add_to) override;

    void setSpriteLoader(sprite_loader* loader) { m_loader = loader; }
    void genererApercu();
    
    bool isApercuActif() const { return m_apercuActif; }

    const QMap<QString, int>& getHistoriqueIndices() const { return m_historiqueIndices; }
    ObjectLayer* getCalqueTemporaire() const { return m_calqueTemporaire; }

private:
    void mettreAJourSelection();

    sprite_loader* m_loader;
    
    bool m_enSelection;
    bool m_apercuActif; // True when the mouse is released and the preview is visible
    QPoint m_pointDepart;
    QRect m_rectSelection;

    // Parameters
    int m_espacement;
    float m_echelle;
    float m_rotation;
    int m_seed;

    // We keep a temporary ObjectLayer internally for the preview
    ObjectLayer* m_calqueTemporaire;

    QMap<QString, int> m_historiqueIndices;
};