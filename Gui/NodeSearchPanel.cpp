/* ***** BEGIN LICENSE BLOCK *****
 * This file is part of Natron <https://natrongithub.github.io/>.
 *
 * Natron is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 * ***** END LICENSE BLOCK ***** */

#include <Python.h>

#include "Gui/NodeSearchPanel.h"

CLANG_DIAG_OFF(deprecated)
CLANG_DIAG_OFF(uninitialized)
#include <QVBoxLayout>
CLANG_DIAG_ON(deprecated)
CLANG_DIAG_ON(uninitialized)

#include "Gui/Gui.h"
#include "Gui/NodeCreationSearchWidget.h"
#include "Gui/NodeGraph.h"

NATRON_NAMESPACE_ENTER

struct NodeSearchPanelPrivate
{
    NodeCreationSearchWidget* searchWidget;

    NodeSearchPanelPrivate()
        : searchWidget(0)
    {
    }
};

NodeSearchPanel::NodeSearchPanel(Gui* gui)
    : QWidget(gui)
    , PanelWidget(this, gui)
    , _imp(new NodeSearchPanelPrivate)
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    _imp->searchWidget = new NodeCreationSearchWidget(buildNodeCreationSearchCandidates(), this);
    layout->addWidget(_imp->searchWidget);
    connect(_imp->searchWidget, SIGNAL(nodeChosen(QString,int)),
            this, SLOT(onNodeChosen(QString,int)));
    connect(_imp->searchWidget, SIGNAL(searchCancelled()),
            this, SLOT(onSearchCancelled()));
}

NodeSearchPanel::~NodeSearchPanel()
{
}

void
NodeSearchPanel::onPanelMadeCurrent()
{
    _imp->searchWidget->focusSearchField(true);
}

void
NodeSearchPanel::onSearchCancelled()
{
    _imp->searchWidget->clearSearch();
    _imp->searchWidget->focusSearchField(false);
}

void
NodeSearchPanel::onNodeChosen(const QString& pluginID,
                              int majorVersion)
{
    NodeGraph* graph = getGui()->getLastSelectedGraph();
    if (!graph) {
        graph = getGui()->getNodeGraph();
    }
    if (!graph) {
        return;
    }

    const NodePtr created = graph->createNodeFromSearchCandidate(pluginID,
                                                                 majorVersion,
                                                                 graph->getPreferredNodeCreationPosition());
    if (created) {
        _imp->searchWidget->recordUse(pluginID, majorVersion);
        _imp->searchWidget->clearSearch();
        _imp->searchWidget->focusSearchField(false);
    }
}

NATRON_NAMESPACE_EXIT

NATRON_NAMESPACE_USING
#include "moc_NodeSearchPanel.cpp"
