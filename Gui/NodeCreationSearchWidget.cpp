/* ***** BEGIN LICENSE BLOCK *****
 * This file is part of Natron <https://natrongithub.github.io/>.
 *
 * Natron is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 * ***** END LICENSE BLOCK ***** */

// ***** BEGIN PYTHON BLOCK *****
#include <Python.h>
// ***** END PYTHON BLOCK *****

#include "Gui/NodeCreationSearchWidget.h"

#include <algorithm>
#include <limits>

CLANG_DIAG_OFF(deprecated)
CLANG_DIAG_OFF(uninitialized)
#include <QAbstractItemView>
#include <QEvent>
#include <QKeyEvent>
#include <QListView>
#include <QModelIndex>
#include <QSettings>
#include <QStringListModel>
#include <QTextDocument>
#include <QVBoxLayout>
CLANG_DIAG_ON(deprecated)
CLANG_DIAG_ON(uninitialized)

#include "Engine/AppManager.h"
#include "Engine/Plugin.h"

#include <ofxCore.h>
#include <ofxhImageEffect.h>
#include <ofxhPluginCache.h>
#include <ofxhImageEffectAPI.h>

#include "Gui/GuiApplicationManager.h"
#include "Gui/LineEdit.h"

NATRON_NAMESPACE_ENTER

namespace {

static bool
isCaseInsensitiveSubsequence(const QString& text,
                             const QString& query)
{
    int nextCharacter = 0;
    for (int i = 0; i < query.size(); ++i) {
        nextCharacter = text.indexOf(query.at(i), nextCharacter, Qt::CaseInsensitive);
        if (nextCharacter == -1) {
            return false;
        }
        ++nextCharacter;
    }
    return true;
}

static QString
normalizeSearchText(const QString& text)
{
    return text.toLower().simplified();
}

static QString
plainTextDescription(const QString& description)
{
    if (description.isEmpty()) {
        return QString();
    }
    if (!Qt::mightBeRichText(description)) {
        return normalizeSearchText(description);
    }
    QTextDocument document;
    document.setHtml(description);
    return normalizeSearchText(document.toPlainText());
}

static QString
descriptionFromOfxDescriptor(const OFX::Host::ImageEffect::Descriptor& descriptor)
{
    try {
        const std::string& description = descriptor.getProps().getStringProperty(kOfxPropPluginDescription);
        return plainTextDescription(QString::fromUtf8(description.c_str()));
    } catch (...) {
        return QString();
    }
}

static QString
descriptionForPlugin(const Plugin* plugin)
{
    ContextEnum context;
    OFX::Host::ImageEffect::Descriptor* descriptor = plugin->getOfxDesc(&context);
    QString description;
    if (descriptor) {
        description = descriptionFromOfxDescriptor(*descriptor);
    }
    if (description.isEmpty()) {
        OFX::Host::ImageEffect::ImageEffectPlugin* ofxPlugin = plugin->getOfxPlugin();
        if (ofxPlugin) {
            // getDescriptor() returns the already cached base descriptor; it does not run the plug-in.
            description = descriptionFromOfxDescriptor(ofxPlugin->getDescriptor());
        }
    }
    return description;
}

static bool
isWordCharacter(const QChar& character)
{
    return character.isLetterOrNumber() || character == QLatin1Char('_');
}

static int
wholeWordPosition(const QString& text,
                  const QString& word)
{
    int position = text.indexOf(word);
    while (position != -1) {
        const int end = position + word.size();
        if ((position == 0 || !isWordCharacter(text.at(position - 1))) &&
            (end == text.size() || !isWordCharacter(text.at(end)))) {
            return position;
        }
        position = text.indexOf(word, position + 1);
    }
    return -1;
}

struct CandidateMatch
{
    NodeCreationSearchCandidate candidate;
    int tier;
    int quality;

    CandidateMatch(const NodeCreationSearchCandidate& candidate_, int tier_, int quality_)
        : candidate(candidate_)
        , tier(tier_)
        , quality(quality_)
    {
    }
};

static bool
matchTokensContiguously(const QString& text,
                        const QStringList& tokens,
                        bool wholeWords,
                        int* quality)
{
    int totalPosition = 0;
    for (QStringList::const_iterator token = tokens.begin(); token != tokens.end(); ++token) {
        const int position = wholeWords ? wholeWordPosition(text, *token) : text.indexOf(*token);
        if (position == -1) {
            return false;
        }
        totalPosition += position;
    }
    *quality = totalPosition;
    return true;
}

static bool
matchTokensInNameOrDescription(const QString& name,
                               const QString& description,
                               const QStringList& tokens,
                               int* quality)
{
    int totalPosition = 0;
    bool usedDescription = false;
    for (QStringList::const_iterator token = tokens.begin(); token != tokens.end(); ++token) {
        const int namePosition = name.indexOf(*token);
        const int descriptionPosition = description.indexOf(*token);
        if (namePosition == -1 && descriptionPosition == -1) {
            return false;
        }
        if (namePosition != -1) {
            totalPosition += namePosition;
        } else {
            usedDescription = true;
            totalPosition += descriptionPosition;
        }
    }
    if (!usedDescription) {
        return false;
    }
    *quality = totalPosition;
    return true;
}

static bool
matchTokensAsSubsequences(const QString& name,
                          const QStringList& tokens)
{
    for (QStringList::const_iterator token = tokens.begin(); token != tokens.end(); ++token) {
        if (!isCaseInsensitiveSubsequence(name, *token)) {
            return false;
        }
    }
    return true;
}

static bool
rankCandidate(const NodeCreationSearchCandidate& candidate,
              const QString& query,
              const QStringList& tokens,
              CandidateMatch* match)
{
    const QString name = candidate.normalizedName.isEmpty()
                             ? normalizeSearchText(candidate.matchText)
                             : candidate.normalizedName;
    int quality = 0;
    if (name == query) {
        *match = CandidateMatch(candidate, 0, 0);
    } else if (matchTokensContiguously(name, tokens, true, &quality)) {
        *match = CandidateMatch(candidate, 1, quality);
    } else if (matchTokensContiguously(name, tokens, false, &quality)) {
        *match = CandidateMatch(candidate, 2, quality);
    } else if (matchTokensInNameOrDescription(name, candidate.descriptionText, tokens, &quality)) {
        *match = CandidateMatch(candidate, 3, quality);
    } else if (matchTokensAsSubsequences(name, tokens)) {
        *match = CandidateMatch(candidate, 4, 0);
    } else {
        return false;
    }
    return true;
}

static bool
sortCandidates(const NodeCreationSearchCandidate& a,
               const NodeCreationSearchCandidate& b)
{
    if (a.weight != b.weight) {
        return a.weight > b.weight;
    }
    const int labelOrder = QString::compare(a.displayLabel, b.displayLabel, Qt::CaseInsensitive);
    if (labelOrder != 0) {
        return labelOrder < 0;
    }
    const int pluginOrder = QString::compare(a.pluginID, b.pluginID, Qt::CaseInsensitive);
    if (pluginOrder != 0) {
        return pluginOrder < 0;
    }
    return a.majorVersion > b.majorVersion;
}

static bool
sortCandidateMatches(const CandidateMatch& a,
                     const CandidateMatch& b)
{
    if (a.tier != b.tier) {
        return a.tier < b.tier;
    }
    if (a.quality != b.quality) {
        return a.quality < b.quality;
    }
    return sortCandidates(a.candidate, b.candidate);
}

static QString
pluginWeightKey(const QString& pluginID,
                int majorVersion)
{
    return pluginID + QString::number(majorVersion) + QString::fromUtf8("_tab_weight");
}

} // anonymous namespace

std::vector<NodeCreationSearchCandidate>
buildNodeCreationSearchCandidates()
{
    const PluginsMap& plugins = appPTR->getPluginsList();
    std::vector<NodeCreationSearchCandidate> candidates;
    QSettings settings(QString::fromUtf8(NATRON_ORGANIZATION_NAME),
                       QString::fromUtf8(NATRON_APPLICATION_NAME));

    for (PluginsMap::const_iterator pluginIt = plugins.begin(); pluginIt != plugins.end(); ++pluginIt) {
        if (pluginIt->second.empty()) {
            continue;
        }
        const bool hasMultipleVersions = pluginIt->second.size() > 1;
        bool isNewestCreatableVersion = true;
        for (PluginVersionsOrdered::const_reverse_iterator versionIt = pluginIt->second.rbegin();
             versionIt != pluginIt->second.rend(); ++versionIt) {
            Plugin* plugin = *versionIt;
            if (!plugin->getIsUserCreatable()) {
                continue;
            }

            NodeCreationSearchCandidate candidate;
            candidate.pluginID = plugin->getPluginID();
            candidate.majorVersion = plugin->getMajorVersion();
            candidate.displayLabel = (!hasMultipleVersions || isNewestCreatableVersion)
                                         ? plugin->generateUserFriendlyPluginID()
                                         : plugin->generateUserFriendlyPluginIDMajorEncoded();
            candidate.matchText = candidate.displayLabel;
            const int bracket = candidate.matchText.lastIndexOf(QString::fromUtf8("  ["));
            if (bracket != -1) {
                candidate.matchText.truncate(bracket);
            }
            candidate.normalizedName = normalizeSearchText(candidate.matchText);
            candidate.descriptionText = descriptionForPlugin(plugin);
            candidate.weight = settings.value(pluginWeightKey(candidate.pluginID,
                                                               candidate.majorVersion),
                                              QVariant(0)).toInt();
            candidates.push_back(candidate);
            isNewestCreatableVersion = false;
        }
    }
    return candidates;
}

QString
nodeCreationSearchTextForPlugin(const std::vector<NodeCreationSearchCandidate>& candidates,
                                const QString& pluginID)
{
    for (std::vector<NodeCreationSearchCandidate>::const_iterator it = candidates.begin();
         it != candidates.end(); ++it) {
        if (it->pluginID == pluginID) {
            return it->matchText;
        }
    }
    return QString();
}

struct NodeCreationSearchWidgetPrivate
{
    LineEdit* searchField;
    QListView* listView;
    QStringListModel* model;
    std::vector<NodeCreationSearchCandidate> candidates;
    std::vector<NodeCreationSearchCandidate> visibleCandidates;
    NodeCreationSearchCandidate selectedCandidate;
    bool hasSelectedCandidate;

    NodeCreationSearchWidgetPrivate()
        : searchField(0)
        , listView(0)
        , model(0)
        , hasSelectedCandidate(false)
    {
    }
};

NodeCreationSearchWidget::NodeCreationSearchWidget(const std::vector<NodeCreationSearchCandidate>& candidates,
                                                     QWidget* parent)
    : QWidget(parent)
    , _imp(new NodeCreationSearchWidgetPrivate)
{
    _imp->candidates = candidates;

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    _imp->searchField = new LineEdit(this);
    _imp->listView = new QListView(this);
    _imp->model = new QStringListModel(this);
    _imp->listView->setModel(_imp->model);
    _imp->listView->setSelectionMode(QAbstractItemView::SingleSelection);
    _imp->listView->setEditTriggers(QAbstractItemView::NoEditTriggers);

    layout->addWidget(_imp->searchField);
    layout->addWidget(_imp->listView);

    _imp->searchField->installEventFilter(this);
    connect(_imp->searchField, SIGNAL(textChanged(QString)), this, SLOT(filterText(QString)));
    connect(_imp->listView, SIGNAL(clicked(QModelIndex)), this, SLOT(onItemClicked(QModelIndex)));

    filterText(QString());
}

NodeCreationSearchWidget::~NodeCreationSearchWidget()
{
}

void
NodeCreationSearchWidget::setSearchText(const QString& text)
{
    _imp->searchField->setText(text);
}

void
NodeCreationSearchWidget::focusSearchField(bool selectAll)
{
    _imp->searchField->setFocus();
    if (selectAll) {
        _imp->searchField->selectAll();
    }
}

void
NodeCreationSearchWidget::selectAllSearchText()
{
    _imp->searchField->selectAll();
}

void
NodeCreationSearchWidget::clearSearch()
{
    _imp->searchField->clear();
}

QString
NodeCreationSearchWidget::selectedPluginID(int* majorVersion) const
{
    if (majorVersion) {
        *majorVersion = -1;
    }
    if (!_imp->hasSelectedCandidate) {
        return QString();
    }
    if (majorVersion) {
        *majorVersion = _imp->selectedCandidate.majorVersion;
    }
    return _imp->selectedCandidate.pluginID;
}

void
NodeCreationSearchWidget::recordUse(const QString& pluginID,
                                    int majorVersion)
{
    for (std::vector<NodeCreationSearchCandidate>::iterator it = _imp->candidates.begin(); it != _imp->candidates.end(); ++it) {
        if (it->pluginID == pluginID && it->majorVersion == majorVersion) {
            ++it->weight;
            QSettings settings(QString::fromUtf8(NATRON_ORGANIZATION_NAME), QString::fromUtf8(NATRON_APPLICATION_NAME));
            settings.setValue(pluginWeightKey(pluginID, majorVersion), QVariant(it->weight));
            filterText(_imp->searchField->text());
            return;
        }
    }
}

void
NodeCreationSearchWidget::filterText(const QString& text)
{
    _imp->visibleCandidates.clear();
    _imp->hasSelectedCandidate = false;

    const QString query = normalizeSearchText(text);
    if (query.isEmpty()) {
        _imp->visibleCandidates = _imp->candidates;
        std::sort(_imp->visibleCandidates.begin(), _imp->visibleCandidates.end(), sortCandidates);
    } else {
        const QStringList tokens = query.split(QLatin1Char(' '), QString::SkipEmptyParts);
        std::vector<CandidateMatch> matches;
        for (std::vector<NodeCreationSearchCandidate>::const_iterator it = _imp->candidates.begin(); it != _imp->candidates.end(); ++it) {
            CandidateMatch match(*it, std::numeric_limits<int>::max(), 0);
            if (rankCandidate(*it, query, tokens, &match)) {
                matches.push_back(match);
            }
        }
        std::sort(matches.begin(), matches.end(), sortCandidateMatches);
        for (std::vector<CandidateMatch>::const_iterator it = matches.begin(); it != matches.end(); ++it) {
            _imp->visibleCandidates.push_back(it->candidate);
        }
    }

    QStringList labels;
    for (std::vector<NodeCreationSearchCandidate>::const_iterator it = _imp->visibleCandidates.begin(); it != _imp->visibleCandidates.end(); ++it) {
        labels.push_back(it->displayLabel);
    }
    _imp->model->setStringList(labels);
    if (!_imp->visibleCandidates.empty()) {
        _imp->listView->setCurrentIndex(_imp->model->index(0));
    }
}

void
NodeCreationSearchWidget::onItemClicked(const QModelIndex& index)
{
    chooseIndex(index);
}

bool
NodeCreationSearchWidget::eventFilter(QObject* watched,
                                       QEvent* event)
{
    if (watched == _imp->searchField && event->type() == QEvent::KeyPress) {
        QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);
        const int key = keyEvent->key();
        const int count = _imp->model->rowCount();
        if (key == Qt::Key_Escape) {
            Q_EMIT searchCancelled();
            return true;
        }
        if ((key == Qt::Key_Enter) || (key == Qt::Key_Return)) {
            if (count > 0) {
                QModelIndex index = _imp->listView->currentIndex();
                if (!index.isValid()) {
                    index = _imp->model->index(0);
                }
                chooseIndex(index);
            }
            return true;
        }
        if (key == Qt::Key_Down || key == Qt::Key_Up) {
            if (count == 0) {
                return true;
            }
            int row = _imp->listView->currentIndex().row();
            if (row < 0) {
                row = key == Qt::Key_Down ? 0 : count - 1;
            } else if (key == Qt::Key_Down) {
                row = (row + 1) % count;
            } else {
                row = (row + count - 1) % count;
            }
            _imp->listView->setCurrentIndex(_imp->model->index(row));
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void
NodeCreationSearchWidget::chooseIndex(const QModelIndex& index)
{
    const int row = index.row();
    if (row < 0 || row >= static_cast<int>(_imp->visibleCandidates.size())) {
        return;
    }
    _imp->selectedCandidate = _imp->visibleCandidates[row];
    _imp->hasSelectedCandidate = true;
    _imp->listView->setCurrentIndex(_imp->model->index(row));
    Q_EMIT nodeChosen(_imp->selectedCandidate.pluginID, _imp->selectedCandidate.majorVersion);
}

NATRON_NAMESPACE_EXIT

NATRON_NAMESPACE_USING
#include "moc_NodeCreationSearchWidget.cpp"
