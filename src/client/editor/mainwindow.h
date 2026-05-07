#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMouseEvent>
#include <QListWidget>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QWheelEvent>
#include <QPushButton>
#include <QApplication>
#include <QLabel>
#include <QToolButton>
#include <QMenu>
#include <cmath>
#include <limits>
#include <QTimer>
#include <QVBoxLayout>
#include <QCursor>
#include <QEvent>
#include <QEnterEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QStringList>
#include <QResizeEvent>
#include <QCloseEvent>
#include <QImage>
#include <QRect>
#include <QVariantMap>
#include <QObject>
#include <QWebSocket>

class Minimap;

#include "editor/layers/layermanager.h"
#include "editor/tools/toolmanager.h"
#include "editor/tools/objectselectiontool.h"
#include "editor/assets/sprite_window.h"
#include "editor/layers/layerType.h"
#include "sprite_loader.h"
#include "../projects/permission_management.hpp"
#include "editor/chat/chatbox.h"



QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

enum class InteractionMode {
    Brush,
    Eraser,
    ObjectSelection,
    ObjectMove,
    LayerOffset,
    Fill
};

enum class ShapeDrawMode {
    None,
    Circle,
    Rectangle,
    Diamond
};

// ========== CLASSE CLICKABLE LABEL ==========
class ClickableLayerLabel : public QLabel {
    Q_OBJECT
public:
    ClickableLayerLabel(const QString& text, QWidget* parent = nullptr)
        : QLabel(text, parent) {
        setCursor(Qt::IBeamCursor);
    }
    
signals:
    void doubleClicked();
    
protected:
    void mouseDoubleClickEvent(QMouseEvent* event) override {
        Q_UNUSED(event);
        emit doubleClicked();
    }
};

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(int projectId, ProjectRole myProjectRole, int mapWidthPx = 1500, int mapHeightPx = 1500, int scaleMeters = 1, int scalePixels = 1, QWidget *parent = nullptr);
    MainWindow(int mapWidthPx, int mapHeightPx, int scaleMeters = 1, int scalePixels = 1, QWidget *parent = nullptr);
    ~MainWindow();

    //permissions ui
    void setViewerBlockedStyle(QWidget* w, bool blocked);
    bool canEditCurrentProject() const;
    bool canUseEditingTools(Layer* layer) const;
    void updateEditingPerms();                          //block pour viewer certaines perms


    void update_curseur();
    void updateLayerDisplay();

    void sendPoints(const QVector<QPoint>& points, bool includePixelUndo = false);
    void receivePoints(const QVariantMap& payload);

    double getZoom() const { return m_zoom; }
    QPointF getCamera() const { return m_camera; }

    int getMapWidth() const { return m_mapWidthPx; }
    int getMapHeight() const { return m_mapHeightPx; }

    void centerOn(const QPointF& worldPos);

    int getOffsetX() const { return m_offsetX; }
    int getOffsetY() const { return m_offsetY; }


    QWebSocket* getWs() const { return m_ws; }
    void setWs(QWebSocket* ws);
    bool ensureServerConnection();                      // a supp d'ici faut le mettre seulement dans les fichier des requetes/parsing serveur MAIS flemme trop dependant de mainwindow

    void setMyUserId(int userId, const QString& username) {m_myUserId = userId; m_myUsername = username;}
    void setProjectDisplayName(const QString& projectName) { m_projectDisplayName = projectName; }
    QString projectDisplayName() const { return m_projectDisplayName; }
    void loadProjectHistory(const QJsonArray& history);

    QJsonObject buildArchiveDocument() const;
    bool applyArchiveDocument(const QJsonObject& archive, QString* errorMessage = nullptr);
    bool exportVisibleBaseImageToFile(const QString& filePath, QString* errorMessage = nullptr) const;
    bool exportArchiveToFile(const QString& filePath, QString* errorMessage = nullptr) const;


private:
    int m_projectId = -1;
    int m_myUserId = -1;
    ProjectRole m_myProjectRole = ProjectRole::Viewer;

    QString makeTxnId() const;
    void beginUndoTransaction();
    void endUndoTransaction();
    void sendUndoRequest();
    bool hasLocalEditInProgress() const;
    void showUndoInProgressMessage() const;
    void finishUndoRequest(const QString& statusMessage = QString());
    void beginPixelStrokeUndo(PixelLayer* layer);
    void clearPendingPixelUndo();
    void capturePixelUndoPatch(PixelLayer* layer, const QRect& worldRect);
    void capturePixelUndoPatch(PixelLayer* layer, const QVector<QPoint>& points, int brushSize);
    QJsonObject makeUndoCommand(const QString& type, const QJsonObject& payload) const;
    void attachUndoMetadata(QJsonObject& payload, const QJsonArray& undoCommands = QJsonArray()) const;
    QVector<ObjetPlace> snapshotObjectsByIds(const QVector<ObjetPlace>& objects, const QStringList& objectIds) const;
    QVector<ObjetPlace> snapshotObjectsByIds(const ObjectLayer* layer, const QStringList& objectIds) const;
    QJsonArray buildRestoreCommandsForObjects(int layerId, const QVector<ObjetPlace>& objects) const;
    QJsonObject serializeLayerSnapshot(const Layer* layer) const;
    QJsonArray buildRestoreCommandsForLayerSnapshot(const QJsonObject& layerSnapshot) const;

    QRect importedVisibleContentBounds() const;
    void initializeProjectMenuAndToolbar();
    void initializeSpriteDockAndDnD();
    void initializeShortcutsAndTracking();
    void initializeEditorConnections();
    void initializeStatusWidgetsAndInitialState();
    void initializeChattingWindow();
    Ui::MainWindow *ui;
    ToolManager toolManager;
    sprite_loader sprites;
    LayerManager layer_manager;
    sprite_window *m_spriteSelector = nullptr;

    QRect calculateBoundingRect(const QVector<QPoint>& points);

    int m_requestCounter = 0;

    QWebSocket* m_ws = nullptr;
    bool m_serverDisconnectHandled = false;

    double m_zoom = 1.0;
    QPointF m_camera{0, 0};

    QPoint screenToWorld(const QPoint& p) const;
    void applyZoomAt(const QPoint& screenPos, double zoomFactor);
    void zoomAtViewportCenter(double zoomFactor);
    void enableMouseTrackingRecursively(QWidget* widget);

    int m_offsetX = 310;
    int m_offsetY = 60;

    int m_mapWidthPx = 1500;
    int m_mapHeightPx = 1500;
    int m_scaleMeters = 1;
    int m_scalePixels = 1;
    double m_metersPerPixel = 1.0;
    QLabel* m_scaleIndicator = nullptr;

    QVector<QPoint> m_pointsTraitCourant;
    QTimer* m_timerReseau;
    bool m_hasSentChunkDuringCurrentStroke = false;
    QString m_currentUndoTxnId;

    // Requête Ctrl+Z en attente de réponse serveur.
    // Tant que ce booléen vaut true, on ignore les autres Ctrl+Z et on bloque
    // les nouvelles éditions locales pour éviter qu'une ancienne demande d'undo
    // annule un trait ou un objet ajouté juste après.
    bool m_undoRequestInProgress = false;

    // Undo pixel par patch : on ne sauvegarde plus toute l'image du calque.
    // Pendant le trait, on garde uniquement la zone touchée avant modification.
    // Le Ctrl+Z restaure donc un petit morceau d'image au lieu du calque complet.
    QImage m_pendingPixelUndoPatchImage;
    QRect m_pendingPixelUndoPatchRect;
    int m_pendingPixelUndoLayerId = -1;
    int m_selectedSpritePlacementIndex = -1;
    bool m_isObjectBrushStroke = false;
    bool m_isObjectEraserStroke = false;
    QPointF m_lastObjectBrushCursorWorld;
    qreal m_distanceSinceLastObjectPlacement = 0.0;
    qreal m_nextObjectPlacementSpacing = 1.0;
    QPoint m_lastObjectEraserWorld;

    QCursor m_mapCursor;

    QPushButton* m_btnObjectSelection = nullptr;
    QPushButton* m_btnLayerOffset     = nullptr;
    QPushButton* m_btnZoomIn          = nullptr;
    QPushButton* m_btnZoomOut         = nullptr;
    QToolButton* m_btnShapes          = nullptr;
    QMenu* m_shapesMenu               = nullptr;
    QToolButton* m_btnAddLayer          = nullptr;
    QMenu* m_layerTypeMenu              = nullptr;
    QPushButton* m_btnFill = nullptr;


    // constante de rotation
    static constexpr float ROTATION_STEP = 5.0f;  // degrés

    // constante de redimensionnement
    static constexpr float SCALE_STEP = 1.1f;      //  facteur multiplicatif (10% plus grand/petit)
    static constexpr float SCALE_MIN = 0.1f;       //  échelle minimale
    static constexpr float SCALE_MAX = 5.0f;  
    
    // Redimensionnement via touches + et -
    bool m_isScalingWithKeys = false;
    float m_keyScaleAccumulator = 1.0f;

    // Rotation
    void sendObjectRotation(int layerId, const QStringList& objectIds, float angleDelta, const QPointF& center = QPointF());
    void receiveObjectRotation(const QVariantMap& rawPayload);

    // Redimensionnement
    void sendObjectScale(int layerId, const QStringList& objectIds, float scaleFactor, const QPointF& center = QPointF());
    void receiveObjectScale(const QVariantMap& rawPayload);

    // Drag de couche (mode LayerOffset)
    bool   m_isDraggingLayer = false;
    QPoint m_layerDragLastScreen;
    QPoint m_layerDragInitialOffset;

    // Lock de couche
    bool   m_isLockingLayer = false;
    QPoint m_layerLockLastScreen;

    QString m_myUsername;
    QString m_projectDisplayName;
    bool m_isReplayingHistory = false;
    bool m_pendingCanvasRefresh = false;
    bool m_pendingLayerPanelRefresh = false;

    // === VERROU DE COUCHE ===
    bool isLayerEditableByMe(Layer* layer) const;
    void showLayerLockedWarning(const QString& lockedByUsername);

    // Offset de couche — uniquement le bouton reset
    QPushButton* m_btnOffsetReset = nullptr;

    static constexpr int OFFSET_STEP = 10;
    InteractionMode m_interactionMode = InteractionMode::Brush;
    StrokeShape     m_brushShape = StrokeShape::Round;
    ShapeDrawMode   m_shapeDrawMode = ShapeDrawMode::None;
    bool            m_isDraggingShape = false;
    QPoint          m_shapeAnchorWorld;
    QPoint          m_shapeCurrentWorld;
    ObjectSelectionTool m_objectSelectionTool;
    struct CopiedObjectData {
        QImage sprite;
        QPoint relativeCenter;
    };

    QVector<CopiedObjectData> m_copiedObjects;
    QPoint m_copyAnchorWorld;
    int m_pasteCount = 0;

    ChatBox* m_chat = nullptr;

    bool isInMapViewport(const QPoint& pos) const;
    void refreshCursorForPosition(const QPoint& pos);

    QRect worldRectToScreenRect(const QRect& worldRect, int paddingPx = 0) const;
    QRect strokeDirtyRect(const QPoint& a, const QPoint& b, int brushSize) const;
    
    void setupModeButtons();
    void updateFillButtonState();
    void setupOffsetButtons();
    void updateModeButtons();
    void updateShapesButtonLabel();
    void setBrushShape(StrokeShape shape);
    void setInteractionMode(InteractionMode mode);
    void updateLeftPanelLayout(); 
    void updateTopToolbarLayout();
    void updateBrushOpacityControls();
    void updateScaleIndicator();
    QString formatDistanceMeters(double meters) const;
    double toolSizeMetersFromPixels(double pixels) const;
    int toolSizePixelsFromMeters(double meters) const;
    void updateToolSizeLabel(int sliderValue);
    QRect selectionRectFromPoints(const QPoint& a, const QPoint& b) const;
    QRect currentShapeRectWorld() const;
    QVector<QPoint> buildShapeStrokePoints(const QRect& worldRect) const;
    void drawShapePreview(QPainter& painter) const;
    bool isShapeDrawingActive() const;
    QPoint screenToClampedWorldInMap(const QPoint& screenPos) const;
    ObjectLayer* selectedObjectLayer();
    ObjectLayer* currentEditableObjectLayer(bool preferSelectedLayer = true);

    void toggle_sprite_window();
    void reloadSpriteWindow();
    int chooseRandomSelectedSpriteIndex() const;
    qreal computeSpritePlacementSpacing(int spriteIndex) const;
    bool startObjectBrushStroke(const QPoint& screenPos);
    void updateObjectBrushStroke(const QPoint& screenPos);
    void finishObjectBrushStroke();
    bool startObjectEraserStroke(const QPoint& screenPos);
    void updateObjectEraserStroke(const QPoint& screenPos);
    void finishObjectEraserStroke();
    void eraseObjectsOnObjectLayer(ObjectLayer* objectLayer, const QPoint& fromWorld, const QPoint& toWorld);
    QPoint clampWorldToMap(const QPoint& worldPos) const;
    QPoint defaultSpriteDropWorldPos() const;
    ObjectLayer* ensureActiveObjectLayer();
    PixelLayer* ensureActivePixelLayer();
    bool placeSpriteOnMap(int spriteIndex, const QPoint& worldPos);
    void sendSpritePlacement(int layerId, int spriteIndex, const QPoint& worldPos, int penWidth, const QString& objectId, float rotation = 0.0f, float scale = 1.0f);
    void receiveSpritePlacement(const QVariantMap& rawPayload);
    void sendObjectMove(int layerId, const QStringList& objectIds, const QPoint& delta);
    void receiveObjectMove(const QVariantMap& rawPayload);
    void sendObjectDelete(int layerId, const QStringList& objectIds, const QJsonArray& deletedObjects = QJsonArray());
    void receiveObjectDelete(const QVariantMap& rawPayload);
    void deleteSelectedObjects();
    void copySelectedObjects();
    void pasteCopiedObjects();
    bool sendSpritePlacementImage(int layerId, const QImage& spriteImage, const QPoint& worldPos, const QString& objectId);
    bool tryPlaceSelectedSpriteAt(const QPoint& screenPos);

    QImage renderVisibleBaseImage() const;
    void promptExportImage();
    void promptExportArchive();

    void sendLayerBitmapReplace(int layerId, const QImage& image, const QImage& previousImage = QImage());  
    void receiveLayerBitmapReplace(const QVariantMap& rawPayload);
    void receiveLayerBitmapPatchReplace(const QVariantMap& rawPayload);                                          
    void sendLayerVisibility(int layerId, bool visible, int oldVisible = -1);                               
    void receiveLayerVisibility(const QVariantMap& rawPayload);                                             

    void sendProjectSpritesSync(const QVector<QImage>& spritesToSync);                 
    void receiveProjectSpritesSync(const QVariantMap& rawPayload);
    void applyIncomingEvent(const QVariantMap& data);
    void markVisualStateDirty(bool layerPanelChanged = false);

    void refreshMinimap();
    Minimap* m_minimap = nullptr;

protected:
    // ===== Event ======
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void repositionChat();

private slots:
    // ===== OUTILS =====
    void choix_brosse();
    void choix_gomme();
    void choix_selection_objets();
    void choix_decalage_objets();
    void choix_remplissage();
    void changer_taille(int valeur);
    void changer_opacite(int valeur);
    void changer_couleur();

    // rotation des objets
    void rotateSelectedObjectsCounterClockwise();
    void rotateSelectedObjectsClockwise();

    // redimensionnement des objets
    void scaleSelectedObjectsUp();
    void scaleSelectedObjectsDown();

    // ===== CALQUES =====
    void setupAddLayerButton();
    void onAddPixelLayer();
    void onAddObjectLayer();
    void onRemoveLayer();                                       
    void onLayerClicked(QListWidgetItem* item);                 
    //void onLayerDoubleClicked(QListWidgetItem* item);
    void onLayerVisibilityChanged(QListWidgetItem* item);       

    // ===== CALQUES OFFSET =====
    void choix_layer_offset();
    void onLayerOffsetReset();

    // ===== CALQUES SYNC =====
    void sendMsgLayerCreationSuppr(const QString& action, int layerId, const QString& layerName = "", LayerType layerType = LayerType::unknown, const QJsonObject& deletedLayerSnapshot = QJsonObject());
    void sendMsgLayerPriority(int layerId, int newIndex, int oldIndex = -1);
    void sendMsgLayerOffset(int layerId, int offsetX, int offsetY, int oldOffsetX = std::numeric_limits<int>::min(), int oldOffsetY = std::numeric_limits<int>::min());
    void sendMsgLayerLock(int layerId);
    void sendMsgLayerUnlock(int layerId);
    void sendMsgLayerRename(int layerId, const QString& newName);

    void receivedMsgLayer(const QString& type, const QVariantMap& payload); //recoit tt les types de msg lier aux layers


    // ===== Synchro =====
    void onTextMessageReceived(const QString &message);
    void onServerDisconnected();
    void envoyerTraitEnCours();

    // ===== Chatting =====
    void sendChatMessage(const QString &text);
    void ReqChatHistory();
    void showChatMessage(const QVariantMap& payload);
    
    void receivedMsgChat(const QString& type, const QVariantMap& payload);
};

#endif // MAINWINDOW_H
