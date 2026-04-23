#pragma once

#include <QBuffer>
#include <QImage>
#include <QIODevice>
#include <QRegularExpression>
#include <QString>

namespace mainwindow_detail {

inline QString encodeImageToBase64Png(const QImage& image)
{
    if (image.isNull()) {
        return QString();
    }

    QByteArray pngBytes;
    QBuffer buffer(&pngBytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return QString::fromLatin1(pngBytes.toBase64());
}

inline QImage decodeImageFromBase64Png(const QString& base64)
{
    if (base64.isEmpty()) {
        return QImage();
    }

    const QByteArray bytes = QByteArray::fromBase64(base64.toLatin1());
    QImage image;
    image.loadFromData(bytes, "PNG");
    return image;
}

inline QString defaultProjectFileStem(const QString& name)
{
    QString stem = name.trimmed();
    if (stem.isEmpty()) {
        stem = QStringLiteral("project");
    }

    stem.replace(QRegularExpression(QStringLiteral(R"([^A-Za-z0-9_\-]+)")), QStringLiteral("_"));
    stem.replace(QRegularExpression(QStringLiteral(R"(_+)")), QStringLiteral("_"));
    stem.remove(QRegularExpression(QStringLiteral(R"(^_+|_+$)")));

    if (stem.isEmpty()) {
        stem = QStringLiteral("project");
    }
    return stem;
}

} // namespace mainwindow_detail
