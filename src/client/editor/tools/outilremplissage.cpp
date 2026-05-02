#include "outilremplissage.h"
#include <random>
#include <QUuid>

// ============================================================================
// Construction
// ============================================================================

outilremplissage::outilremplissage(sprite_loader* loader) 
    : outil(), 
      m_loader(loader),
      m_enSelection(false),
      m_apercuActif(false),
      m_espacement(32), 
      m_echelle(1.0f), 
      m_rotation(0.0f), 
      m_seed(42),
      m_calqueTemporaire(nullptr)
{
}

outilremplissage::~outilremplissage()
{
    annulerRemplissage();
}

// ============================================================================
// Gestion de la souris (Sélection)
// ============================================================================

void outilremplissage::onMousePress(const QPoint& worldPos) {
    if (m_apercuActif) return;
    m_enSelection = true;
    m_pointDepart = worldPos;
    m_rectSelection = QRect(m_pointDepart, m_pointDepart);
}

void outilremplissage::onMouseMove(const QPoint& worldPos) {
    if (m_enSelection) {
        m_rectSelection = QRect(m_pointDepart, worldPos).normalized();
    }
}

void outilremplissage::onMouseRelease(const QPoint& worldPos) {
    if (m_enSelection) {
        m_enSelection = false;
        m_rectSelection = QRect(m_pointDepart, worldPos).normalized();
        
        if (m_rectSelection.width() > 5 && m_rectSelection.height() > 5) {
            m_apercuActif = true;
            genererApercu();
            
        }
    }
}

// ============================================================================
// Génération de l'Aperçu (Calque Temporaire)
// ============================================================================
void outilremplissage::genererApercu()
{
    if (!m_loader || !m_apercuActif) return;

    QVector<int> indicesSelectionnes = m_loader->getSelectedIndices();
    if (indicesSelectionnes.isEmpty()) return;

    if (m_calqueTemporaire) {
        delete m_calqueTemporaire;
    }

    int w = m_rectSelection.right() + 100;
    int h = m_rectSelection.bottom() + 100;
    m_calqueTemporaire = new ObjectLayer(m_loader, -1, "TempFill", w, h);

    std::mt19937 rng(m_seed);
    std::uniform_int_distribution<int> variation(-5, 5);
    std::uniform_int_distribution<int> choixSprite(0, indicesSelectionnes.size() - 1);

    m_historiqueIndices.clear(); //vider l'ancien historique

    for (int y = m_rectSelection.top(); y < m_rectSelection.bottom(); y += m_espacement) {
        for (int x = m_rectSelection.left(); x < m_rectSelection.right(); x += m_espacement) {
            
            QPoint pos(x + variation(rng), y + variation(rng));
            
            if (m_rectSelection.contains(pos)) {
                int indexAleatoire = indicesSelectionnes[choixSprite(rng)];
                QImage spriteOriginal = m_loader->getSprite(indexAleatoire);

                if (!spriteOriginal.isNull()) {
                    int basePenWidth = 5; 
                    
                    QString nouvelId = QUuid::createUuid().toString(QUuid::WithoutBraces);
                    
                    bool succes = m_calqueTemporaire->placeSpriteImageAtLayerPos(
                        spriteOriginal, 
                        pos, 
                        basePenWidth, 
                        nouvelId, // On passe notre ID explicite
                        m_rotation, 
                        m_echelle
                    );

                    // Si le sprite a bien été placé, on sauvegarde son index pour le réseau !
                    if (succes) {
                        m_historiqueIndices.insert(nouvelId, indexAleatoire);
                    }
                }
            }
        }
    }
}

// ============================================================================
// Dessin visuel sur le Canvas (Rendu de l'outil)
// ============================================================================

void outilremplissage::drawPreview(QPainter* painter)
{
    if (m_calqueTemporaire) {
        painter->drawImage(0, 0, m_calqueTemporaire->getImage());
    }

    if (m_apercuActif) {
        painter->save();
        
        QPen contourBleu(Qt::blue, 2, Qt::DashLine);
        painter->setPen(contourBleu);
        painter->setBrush(Qt::NoBrush);
        
        painter->drawRect(m_rectSelection);
        
        painter->restore();
    }
}

// ============================================================================
// Validation et Annulation
// ============================================================================

void outilremplissage::appliquer(const QPoint &point, Layer& couche_actuelle)
{
    (void)point; // On ignore le point car on utilise notre calque temporaire

    if (!m_apercuActif || !m_calqueTemporaire) return;

    // On s'assure que la couche cible est bien une couche d'objets
    if (ObjectLayer* objLayer = dynamic_cast<ObjectLayer*>(&couche_actuelle)) {
        
        // On transfère les objets
        objLayer->addObjects(m_calqueTemporaire->getObjects());
        
        // On nettoie l'aperçu
        annulerRemplissage();
    }
}

void outilremplissage::annulerRemplissage()
{
    if (m_calqueTemporaire) {
        delete m_calqueTemporaire;
        m_calqueTemporaire = nullptr;
    }
    m_enSelection = false;
    m_apercuActif = false;
    m_rectSelection = QRect();
}

// ============================================================================
// Mise à jour via l'UI
// ============================================================================

void outilremplissage::setEspacement(int e) { m_espacement = std::max(1, e); genererApercu(); }
void outilremplissage::setEchelle(float s)  { m_echelle = s; genererApercu(); }
void outilremplissage::setRotation(float r) { m_rotation = r; genererApercu(); }
void outilremplissage::setSeed(int s)       { m_seed = s; genererApercu(); }

float outilremplissage::getTailleCurseur() const { return m_echelle; }
void outilremplissage::setTailleCurseur(float newTailleCurseur) { m_echelle = newTailleCurseur; }
void outilremplissage::updateTailleCurseur(float add_to) { m_echelle += add_to; }