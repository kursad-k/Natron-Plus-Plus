/* ***** BEGIN LICENSE BLOCK *****
 * This file is part of Natron <https://natrongithub.github.io/>.
 *
 * Natron is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 * ***** END LICENSE BLOCK ***** */

#ifndef Gui_NodeCreationSearchWidget_h
#define Gui_NodeCreationSearchWidget_h

// ***** BEGIN PYTHON BLOCK *****
// from <https://docs.python.org/3/c-api/intro.html#include-files>:
// "Since Python may define some pre-processor definitions which affect the standard headers on some systems, you must include Python.h before any standard headers are included."
#include <Python.h>
// ***** END PYTHON BLOCK *****

#include "Global/Macros.h"

CLANG_DIAG_OFF(deprecated)
CLANG_DIAG_OFF(uninitialized)
#include <QString>
#include <QWidget>
CLANG_DIAG_ON(deprecated)
CLANG_DIAG_ON(uninitialized)

#include <vector>
#include <memory>

QT_BEGIN_NAMESPACE
class QEvent;
class QModelIndex;
QT_END_NAMESPACE

NATRON_NAMESPACE_ENTER

struct NodeCreationSearchCandidate
{
    QString pluginID;
    int majorVersion;
    QString displayLabel;
    QString matchText;
    QString normalizedName;
    QString descriptionText;
    int weight;

    NodeCreationSearchCandidate()
        : majorVersion(-1)
        , weight(0)
    {
    }
};

struct NodeCreationSearchWidgetPrivate;

std::vector<NodeCreationSearchCandidate> buildNodeCreationSearchCandidates();
QString nodeCreationSearchTextForPlugin(const std::vector<NodeCreationSearchCandidate>& candidates,
                                        const QString& pluginID);

class NodeCreationSearchWidget
    : public QWidget
{
GCC_DIAG_SUGGEST_OVERRIDE_OFF
    Q_OBJECT
GCC_DIAG_SUGGEST_OVERRIDE_ON

public:

    explicit NodeCreationSearchWidget(const std::vector<NodeCreationSearchCandidate>& candidates,
                                      QWidget* parent = 0);
    virtual ~NodeCreationSearchWidget() OVERRIDE;

    void setSearchText(const QString& text);
    void focusSearchField(bool selectAll);
    void selectAllSearchText();
    void clearSearch();

    QString selectedPluginID(int* majorVersion) const;
    void recordUse(const QString& pluginID, int majorVersion);

Q_SIGNALS:

    void nodeChosen(const QString& pluginID, int majorVersion);
    void searchCancelled();

private Q_SLOTS:

    void filterText(const QString& text);
    void onItemClicked(const QModelIndex& index);

private:

    virtual bool eventFilter(QObject* watched, QEvent* event) OVERRIDE FINAL;
    void chooseIndex(const QModelIndex& index);
    std::unique_ptr<NodeCreationSearchWidgetPrivate> _imp;
};

NATRON_NAMESPACE_EXIT

#endif // Gui_NodeCreationSearchWidget_h
