/* ***** BEGIN LICENSE BLOCK *****
 * This file is part of Natron <https://natrongithub.github.io/>.
 *
 * Natron is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 * ***** END LICENSE BLOCK ***** */

#ifndef Gui_NodeSearchPanel_h
#define Gui_NodeSearchPanel_h

#include <Python.h>

#include "Global/Macros.h"

CLANG_DIAG_OFF(deprecated)
CLANG_DIAG_OFF(uninitialized)
#include <QWidget>
CLANG_DIAG_ON(deprecated)
CLANG_DIAG_ON(uninitialized)
#include <memory>


#include "Gui/PanelWidget.h"
#include "Gui/GuiFwd.h"

NATRON_NAMESPACE_ENTER

struct NodeSearchPanelPrivate;

class NodeSearchPanel
    : public QWidget, public PanelWidget
{
GCC_DIAG_SUGGEST_OVERRIDE_OFF
    Q_OBJECT
GCC_DIAG_SUGGEST_OVERRIDE_ON

public:

    explicit NodeSearchPanel(Gui* gui);
    virtual ~NodeSearchPanel() OVERRIDE;

    virtual void onPanelMadeCurrent() OVERRIDE FINAL;

private Q_SLOTS:
    void onSearchCancelled();

    void onNodeChosen(const QString& pluginID, int majorVersion);

private:

    std::unique_ptr<NodeSearchPanelPrivate> _imp;
};

NATRON_NAMESPACE_EXIT

#endif // Gui_NodeSearchPanel_h
