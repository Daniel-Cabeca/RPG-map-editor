#pragma once

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QString>

namespace rpgmap_archive {

struct Metadata {
    QString projectName;
    int mapWidthPx = 1500;
    int mapHeightPx = 1500;
    int scaleMeters = 1;
    int scalePixels = 1;
};

inline QString ensureExtension(QString path)
{
    if (!path.endsWith(QStringLiteral(".rpgmap"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".rpgmap");
    }
    return path;
}

inline bool saveToFile(QString filePath, const QJsonObject& root, QString* error = nullptr)
{
    filePath = ensureExtension(std::move(filePath));

    if (root.isEmpty()) {
        if (error) *error = QStringLiteral("Le document .rpgmap est vide.");
        return false;
    }

    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) {
            *error = QStringLiteral("Impossible d'écrire le fichier %1.")
                .arg(QFileInfo(filePath).fileName());
        }
        return false;
    }

    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(payload) != payload.size()) {
        if (error) *error = QStringLiteral("Écriture incomplète du fichier .rpgmap.");
        return false;
    }

    if (!file.commit()) {
        if (error) *error = QStringLiteral("Impossible de finaliser l'écriture du fichier .rpgmap.");
        return false;
    }

    return true;
}

inline bool loadFromFile(const QString& filePath, QJsonObject* root, QString* error = nullptr)
{
    if (!root) {
        if (error) *error = QStringLiteral("Paramètre de sortie invalide.");
        return false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = QStringLiteral("Impossible d'ouvrir le fichier %1.")
                .arg(QFileInfo(filePath).fileName());
        }
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) {
            *error = QStringLiteral("Le fichier .rpgmap n'est pas un JSON valide : %1")
                .arg(parseError.errorString());
        }
        return false;
    }

    *root = document.object();
    return true;
}

inline bool extractMetadata(const QJsonObject& root, Metadata* metadata, QString* error = nullptr)
{
    if (!metadata) {
        if (error) *error = QStringLiteral("Paramètre de métadonnées invalide.");
        return false;
    }

    if (root.value(QStringLiteral("format")).toString() != QStringLiteral("rpgmap")) {
        if (error) *error = QStringLiteral("Le fichier n'est pas au format interne rpgmap.");
        return false;
    }

    const int version = root.value(QStringLiteral("version")).toInt(-1);
    if (version != 1) {
        if (error) {
            *error = QStringLiteral("Version .rpgmap non supportée : %1.").arg(version);
        }
        return false;
    }

    const QJsonObject project = root.value(QStringLiteral("project")).toObject();
    const int mapWidthPx = project.value(QStringLiteral("mapWidthPx")).toInt(0);
    const int mapHeightPx = project.value(QStringLiteral("mapHeightPx")).toInt(0);
    const int scaleMeters = project.value(QStringLiteral("scaleMeters")).toInt(0);
    const int scalePixels = project.value(QStringLiteral("scalePixels")).toInt(0);

    if (mapWidthPx <= 0 || mapHeightPx <= 0 || scaleMeters <= 0 || scalePixels <= 0) {
        if (error) {
            *error = QStringLiteral("Le fichier .rpgmap contient des dimensions ou une échelle invalides.");
        }
        return false;
    }

    if (!root.value(QStringLiteral("layers")).isArray()) {
        if (error) *error = QStringLiteral("Le fichier .rpgmap ne contient pas de liste de couches valide.");
        return false;
    }

    metadata->projectName = project.value(QStringLiteral("name")).toString(QStringLiteral("Projet importé"));
    metadata->mapWidthPx = mapWidthPx;
    metadata->mapHeightPx = mapHeightPx;
    metadata->scaleMeters = scaleMeters;
    metadata->scalePixels = scalePixels;
    return true;
}

} // namespace rpgmap_archive
