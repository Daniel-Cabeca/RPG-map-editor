#ifndef TOOLMANAGER_H
#define TOOLMANAGER_H

#include <QList>
#include "outil.h"

class ToolManager {
public:
    ToolManager();
    ~ToolManager();

    outil* getActiveTool() const { return activeTool; }
    void setActiveTool(outil* newActiveTool);

    const QList<outil*>& getTools() const { return tools; }
    int getActiveToolIndex() const { return activeToolIdx; }

private:
    QList<outil*> tools;
    outil* activeTool;
    int activeToolIdx;
};

#endif // TOOLMANAGER_H
