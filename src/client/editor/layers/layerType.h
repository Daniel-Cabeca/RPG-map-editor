#ifndef LAYERTYPE_H
#define LAYERTYPE_H

#include <QString>

enum class LayerType {
    Pixel,
    Object,
    unknown
};

// Fonction utilitaire pour convertir enum en string
inline QString layerTypeToString(LayerType type) {
    switch (type) {
        case LayerType::Pixel:  return "pixel";
        case LayerType::Object: return "object";
        default:                return "unknown";
    }
}

// Fonction utilitaire pour convertir string en enum
inline LayerType stringToLayerType(const QString& str) {
    if (str == "pixel")  return LayerType::Pixel;
    if (str == "object") return LayerType::Object;
    return LayerType::unknown;
}

#endif // LAYERTYPE_H