#pragma once

#include "analysis/PhotoRecord.h"
#include "culling/Decision.h"

#include <QHash>
#include <QObject>

class ComparisonView;
class CullingSession;
class GroupListPanel;
class QUndoStack;
class Toast;

class DecisionController : public QObject
{
    Q_OBJECT

public:
    DecisionController(CullingSession& session, QUndoStack& undoStack, const QList<PhotoRecord>& photos,
                       ComparisonView& comparisonView, GroupListPanel& groupListPanel, Toast& toast,
                       QObject* parent = nullptr);

    void decideCurrentPhoto(Decision decision);
    void cycleCurrentDecision();
    void keepOnlyPhoto(qsizetype position);
    void keepSuggestedPhoto();
    void decideUndecidedPhotos(Decision decision);
    void resetGroup();
    void rightWins();
    void forgetDecisions(const QList<qsizetype>& photoIndexes);
    void showUndoneCommand();
    void showRedoneCommand();

private:
    CullingSession& m_session;
    QUndoStack& m_undoStack;
    const QList<PhotoRecord>& m_photos;
    ComparisonView& m_comparisonView;
    GroupListPanel& m_groupListPanel;
    Toast& m_toast;

    void applyDecisions(const QHash<qsizetype, Decision>& decisions, const QString& text);
    void revealCommand(int commandIndex);
};
