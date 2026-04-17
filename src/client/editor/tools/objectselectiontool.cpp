#include "objectselectiontool.h"

#include <QApplication>
#include <QSet>

#include "editor/layers/objectLayer.h"

namespace {

// Retire de la sélection tous les identifiants qui viennent d'être supprimés.
// On passe par un QSet pour rendre le test d'appartenance plus simple/rapide.
QStringList filteredRemainingIds(const QStringList& selectedIds, const QStringList& removedIds) {
    const QSet<QString> removedSet(removedIds.begin(), removedIds.end());
    QStringList remaining;
    remaining.reserve(selectedIds.size());

    for (const QString& objectId : selectedIds) {
        if (!removedSet.contains(objectId)) {
            remaining.append(objectId);
        }
    }

    return remaining;
}

} // namespace

// ============================================================================
// Fonctions auxiliaires
// ============================================================================


QRect ObjectSelectionTool::rectFromPoints(const QPoint& a, const QPoint& b) {
    // Construit toujours un rectangle "normalisé" (coin haut-gauche -> coin bas-droit),
    // quel que soit l'ordre dans lequel les deux points ont été fournis.
    QRect rect(a, b);
    rect = rect.normalized();

    // Un simple clic (ou un glisser très court) peut produire une largeur/hauteur nulle.
    // On force alors un rectangle minimal de 1x1 pour garder une zone exploitable.
    if (rect.width() == 0) {
        rect.setWidth(1);
    }
    if (rect.height() == 0) {
        rect.setHeight(1);
    }
    return rect;
}

// Remet complètement l'outil dans un état neutre.
// clearRectangle = false permet de conserver visuellement le rectangle courant
// si jamais l'appelant veut le réutiliser juste après.
void ObjectSelectionTool::clear(bool clearRectangle) {
    m_selectedObjectIds.clear();
    m_selectedObjectLayerId = -1;
    m_isSelectingObjects = false;
    m_isMovingSelectedObjects = false;
    m_accumulatedMoveDelta = QPoint();
    if (clearRectangle) {
        m_objectSelectionRectWorld = QRect();
    }
}

// Recalcule le rectangle englobant de la sélection courante.
// Ce rectangle sert surtout pour l'affichage de l'overlay et comme zone de prise
// en main lors d'un déplacement.
void ObjectSelectionTool::refreshBounds(const ObjectLayer* objectLayer) {
    if (!objectLayer || m_selectedObjectIds.isEmpty()) {
        return;
    }

    const QRect bounds = objectLayer->boundingRectForObjects(m_selectedObjectIds);
    if (bounds.isValid() && !bounds.isNull()) {
        // On ajoute une petite marge pour rendre la sélection plus visible et plus facile
        // à attraper avec la souris.
        m_objectSelectionRectWorld = bounds.adjusted(-6, -6, 6, 6);
    }
}

// ============================================================================
// Mode "Sélection" d'objets
// ============================================================================

bool ObjectSelectionTool::beginSelection(ObjectLayer* objectLayer, const QPoint& worldPos, const QPoint& screenPos) {
    if (!objectLayer) {
        return false;
    }

    // Démarre une nouvelle sélection rectangulaire.
    // On mémorise :
    // - le point d'ancrage en coordonnées écran, pour distinguer clic vs drag,
    // - le point d'ancrage en coordonnées monde, pour construire la zone de sélection.
    m_isSelectingObjects = true;
    m_selectionAnchorScreen = screenPos;
    m_selectionCurrentScreen = screenPos;
    m_selectionAnchorWorld = worldPos;
    m_objectSelectionRectWorld = rectFromPoints(worldPos, worldPos);

    // Une nouvelle sélection remplace l'ancienne sélection simple/multiple.
    m_selectedObjectIds.clear();
    m_selectedObjectLayerId = objectLayer->getId();
    return true;
}

void ObjectSelectionTool::updateSelection(const QPoint& worldPos, const QPoint& screenPos) {
    if (!m_isSelectingObjects) {
        return;
    }

    // Pendant le drag, on met à jour à la fois la position écran (pour détecter plus tard
    // s'il s'agissait juste d'un clic) et le rectangle de sélection en coordonnées monde.
    m_selectionCurrentScreen = screenPos;
    m_objectSelectionRectWorld = rectFromPoints(m_selectionAnchorWorld, worldPos);
}

void ObjectSelectionTool::finishSelection(ObjectLayer* objectLayer) {
    if (!m_isSelectingObjects) {
        return;
    }

    m_isSelectingObjects = false;
    if (!objectLayer) {
        return;
    }

    // Si la souris a très peu bougé, on interprète l'action comme un clic simple.
    // Sinon, on l'interprète comme une sélection rectangulaire.
    const bool isClick = (m_selectionCurrentScreen - m_selectionAnchorScreen).manhattanLength()
        < QApplication::startDragDistance();

    if (isClick) {
        const QString clickedObjectId = objectLayer->objectIdAt(m_selectionAnchorWorld);

        // Clic dans le vide : on vide la sélection.
        // Clic sur un objet : on sélectionne uniquement cet objet.
        if (clickedObjectId.isEmpty()) {
            clear();
        } else {
            setSelection(objectLayer->getId(), {clickedObjectId}, objectLayer);
        }
        return;
    }

    // En cas de drag, on sélectionne tous les objets contenus dans le rectangle.
    setSelection(objectLayer->getId(), objectLayer->objectIdsInRect(m_objectSelectionRectWorld), objectLayer);
}

bool ObjectSelectionTool::toggleObject(ObjectLayer* objectLayer, const QString& objectId) {
    if (!objectLayer || objectId.isEmpty()) {
        return false;
    }

    // Une sélection ne peut porter que sur une seule couche objet à la fois.
    // Si l'utilisateur Ctrl-clique sur une autre couche, on repart de zéro.
    if (m_selectedObjectLayerId != -1 && m_selectedObjectLayerId != objectLayer->getId()) {
        clear();
    }

    m_selectedObjectLayerId = objectLayer->getId();

    // Comportement classique du Ctrl+clic :
    // - déjà sélectionné -> on retire l'objet de la sélection
    // - sinon -> on l'ajoute
    const int index = m_selectedObjectIds.indexOf(objectId);
    if (index >= 0) {
        m_selectedObjectIds.removeAt(index);
    } else {
        m_selectedObjectIds.append(objectId);
    }

    if (m_selectedObjectIds.isEmpty()) {
        clear();
    } else {
        refreshBounds(objectLayer);
    }

    return true;
}

// ============================================================================
// Déplacer zone sélectionnée
// ============================================================================


bool ObjectSelectionTool::beginMove(ObjectLayer* objectLayer, const QPoint& worldPos) {
    if (!objectLayer || m_selectedObjectIds.isEmpty()) {
        return false;
    }

    // Zone interactive utilisée pour démarrer le déplacement.
    // En pratique, on essaie d'abord d'utiliser le rectangle d'overlay de sélection ;
    // s'il n'est pas disponible, on retombe sur le vrai bounding box des objets.
    QRect moveZone = m_objectSelectionRectWorld.normalized();
    const QRect objectBounds = objectLayer->boundingRectForObjects(m_selectedObjectIds);
    if (moveZone.isNull() || !moveZone.isValid()) {
        moveZone = objectBounds;
    }

    // Le déplacement ne commence que si l'utilisateur clique dans la zone de la sélection.
    if (!moveZone.contains(worldPos) && !objectBounds.contains(worldPos)) {
        return false;
    }

    m_isMovingSelectedObjects = true;
    m_lastMoveWorld = worldPos;
    m_accumulatedMoveDelta = QPoint();
    return true;
}

bool ObjectSelectionTool::updateMove(ObjectLayer* objectLayer, const QPoint& worldPos) {
    if (!m_isMovingSelectedObjects || !objectLayer) {
        return false;
    }

    // Delta depuis le dernier événement souris traité.
    const QPoint delta = worldPos - m_lastMoveWorld;
    if (delta.isNull()) {
        return false;
    }

    // La couche reste la source de vérité : si elle refuse le déplacement,
    // l'outil n'actualise pas son état local.
    if (!objectLayer->moveObjectsBy(m_selectedObjectIds, delta)) {
        return false;
    }

    m_lastMoveWorld = worldPos;
    m_accumulatedMoveDelta += delta;

    // On translate directement le rectangle de sélection pour garder un rendu fluide
    // pendant le drag, sans devoir recalculer le bounding box à chaque mouvement.
    if (m_objectSelectionRectWorld.isValid() && !m_objectSelectionRectWorld.isNull()) {
        m_objectSelectionRectWorld.translate(delta);
    } else {
        refreshBounds(objectLayer);
    }

    return true;
}

QPoint ObjectSelectionTool::finishMove() {
    if (!m_isMovingSelectedObjects) {
        return QPoint();
    }

    // On termine le drag et on renvoie le déplacement total cumulé.
    // L'appelant peut ensuite s'en servir, par exemple, pour synchroniser l'action
    // avec le serveur en une seule opération logique.
    m_isMovingSelectedObjects = false;
    const QPoint delta = m_accumulatedMoveDelta;
    m_accumulatedMoveDelta = QPoint();
    return delta;
}

void ObjectSelectionTool::setSelection(int layerId, const QStringList& objectIds, const ObjectLayer* objectLayer) {
    // Sélection vide ou layer invalide -> état neutre.
    if (layerId < 0 || objectIds.isEmpty()) {
        clear();
        return;
    }

    m_selectedObjectLayerId = layerId;
    m_selectedObjectIds = objectIds;
    if (objectLayer) {
        refreshBounds(objectLayer);
    }
}

void ObjectSelectionTool::removeObjectsFromSelection(int layerId, const QStringList& objectIds, const ObjectLayer* objectLayer) {
    // Si la suppression concerne une autre couche, ou qu'il n'y a rien à retirer,
    // on ne touche pas à la sélection courante.
    if (layerId != m_selectedObjectLayerId || objectIds.isEmpty() || m_selectedObjectIds.isEmpty()) {
        return;
    }

    // Retire les objets supprimés localement ou reçus via synchronisation réseau.
    m_selectedObjectIds = filteredRemainingIds(m_selectedObjectIds, objectIds);
    if (m_selectedObjectIds.isEmpty()) {
        clear();
    } else if (objectLayer) {
        refreshBounds(objectLayer);
    }
}

bool ObjectSelectionTool::selectionContains(const QPoint& worldPos, const ObjectLayer* objectLayer) const {
    if (!objectLayer || m_selectedObjectIds.isEmpty()) {
        return false;
    }

    // Même logique que pour beginMove() : on considère à la fois le rectangle de sélection
    // affiché à l'écran et, en secours, les bounds réelles des objets.
    QRect moveZone = m_objectSelectionRectWorld.normalized();
    const QRect objectBounds = objectLayer->boundingRectForObjects(m_selectedObjectIds);
    if (moveZone.isNull() || !moveZone.isValid()) {
        moveZone = objectBounds;
    }

    return (moveZone.isValid() && moveZone.contains(worldPos)) || objectBounds.contains(worldPos);
}
