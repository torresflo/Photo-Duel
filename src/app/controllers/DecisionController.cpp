#include "controllers/DecisionController.h"

#include "CountText.h"
#include "comparison/BestPhotoPicker.h"
#include "culling/CullingSession.h"
#include "culling/DecisionCommand.h"
#include "views/ComparisonView.h"
#include "views/GroupListPanel.h"
#include "widgets/Toast.h"

#include <QUndoStack>

DecisionController::DecisionController(CullingSession& session, QUndoStack& undoStack, const QList<PhotoRecord>& photos,
                                       ComparisonView& comparisonView, GroupListPanel& groupListPanel, Toast& toast,
                                       QObject* parent)
    : QObject(parent)
    , m_session(session)
    , m_undoStack(undoStack)
    , m_photos(photos)
    , m_comparisonView(comparisonView)
    , m_groupListPanel(groupListPanel)
    , m_toast(toast)
{
}

void DecisionController::decideCurrentPhoto(Decision decision)
{
    const std::optional<qsizetype> photoIndex = m_comparisonView.currentPhotoIndex();
    if (!photoIndex)
        return;
    applyDecisions({{*photoIndex, decision}}, decision == Decision::Keep ? tr("Keep") : tr("Reject"));
    // In a duel, a rejected challenger is already replaced; a kept one stays until moved past.
    if (m_comparisonView.championPhotoIndex() && m_comparisonView.currentPhotoIndex() == photoIndex)
        m_comparisonView.selectNextPhoto();
}

void DecisionController::cycleCurrentDecision()
{
    const std::optional<qsizetype> photoIndex = m_comparisonView.currentPhotoIndex();
    if (!photoIndex)
        return;
    const Decision current = m_session.decision(*photoIndex);
    const Decision next = current == Decision::Undecided ? Decision::Keep
                          : current == Decision::Keep    ? Decision::Reject
                                                         : Decision::Undecided;
    applyDecisions({{*photoIndex, next}}, tr("Change Decision"));
}

void DecisionController::keepOnlyPhoto(qsizetype position)
{
    const QList<qsizetype>& photoIndexes = m_comparisonView.photoIndexes();
    if (position >= photoIndexes.size())
        return;
    QHash<qsizetype, Decision> decisions;
    for (qsizetype other = 0; other < photoIndexes.size(); ++other)
        decisions.insert(photoIndexes[other], other == position ? Decision::Keep : Decision::Reject);
    applyDecisions(decisions, tr("Keep Only Photo %1").arg(position + 1));
    m_toast.showMessage(tr("Group %1: photo %2 kept, %3 rejected")
                            .arg(m_groupListPanel.currentGroupNumber())
                            .arg(position + 1)
                            .arg(CountText::format(photoIndexes.size() - 1, tr("other"), tr("others"))));
    m_groupListPanel.advanceToNextGroup();
}

void DecisionController::keepSuggestedPhoto()
{
    const std::optional<qsizetype> best = BestPhotoPicker::bestPhoto(m_photos, m_comparisonView.photoIndexes());
    if (!best) {
        m_toast.showMessage(tr("No suggestion yet: sharpness is still being scored"));
        return;
    }
    keepOnlyPhoto(m_comparisonView.photoIndexes().indexOf(*best));
}

void DecisionController::decideUndecidedPhotos(Decision decision)
{
    if (m_comparisonView.photoIndexes().isEmpty())
        return;
    QHash<qsizetype, Decision> decisions;
    for (const qsizetype photoIndex : m_comparisonView.photoIndexes()) {
        if (m_session.decision(photoIndex) == Decision::Undecided)
            decisions.insert(photoIndex, decision);
    }
    applyDecisions(decisions, decision == Decision::Keep ? tr("Keep Undecided") : tr("Reject Undecided"));
    const QString photos = CountText::format(decisions.size(), tr("undecided photo"), tr("undecided photos"));
    m_toast.showMessage(tr("Group %1: %2 %3")
                            .arg(m_groupListPanel.currentGroupNumber())
                            .arg(photos, decision == Decision::Keep ? tr("kept") : tr("rejected")));
    m_groupListPanel.advanceToNextGroup();
}

void DecisionController::resetGroup()
{
    QHash<qsizetype, Decision> decisions;
    for (const qsizetype photoIndex : m_comparisonView.photoIndexes()) {
        if (m_session.decision(photoIndex) != Decision::Undecided)
            decisions.insert(photoIndex, Decision::Undecided);
    }
    if (decisions.isEmpty())
        return;
    applyDecisions(decisions, tr("Reset Group"));
    m_toast.showMessage(tr("Group %1: %2 back to undecided")
                            .arg(m_groupListPanel.currentGroupNumber())
                            .arg(CountText::format(decisions.size(), tr("photo"), tr("photos"))));
}

void DecisionController::rightWins()
{
    const std::optional<qsizetype> champion = m_comparisonView.championPhotoIndex();
    if (!champion) {
        m_toast.showMessage(tr("Press D to compare two photos"));
        return;
    }
    if (m_comparisonView.currentPhotoIndex() == champion)
        return;
    applyDecisions({{*champion, Decision::Reject}}, tr("Right Wins"));
    m_comparisonView.lockCurrentPhoto();
}

void DecisionController::forgetDecisions(const QList<qsizetype>& photoIndexes)
{
    QHash<qsizetype, Decision> forgotten;
    for (const qsizetype photoIndex : photoIndexes)
        forgotten.insert(photoIndex, Decision::Undecided);
    m_session.setDecisions(forgotten);
}

void DecisionController::showUndoneCommand()
{
    // The stack's own connection runs first, so the command index already points past the change.
    revealCommand(m_undoStack.index());
    m_toast.showMessage(tr("Undone: %1").arg(m_undoStack.text(m_undoStack.index())));
}

void DecisionController::showRedoneCommand()
{
    revealCommand(m_undoStack.index() - 1);
    m_toast.showMessage(tr("Redone: %1").arg(m_undoStack.text(m_undoStack.index() - 1)));
}

void DecisionController::applyDecisions(const QHash<qsizetype, Decision>& decisions, const QString& text)
{
    auto command = std::make_unique<DecisionCommand>(m_session, decisions, text);
    if (command->changesAnything())
        m_undoStack.push(command.release());
}

void DecisionController::revealCommand(int commandIndex)
{
    const auto* command = dynamic_cast<const DecisionCommand*>(m_undoStack.command(commandIndex));
    if (!command)
        return;
    // The changed group may be filtered out (or newly matching): it is pinned so it can be shown.
    const qsizetype photoIndex = command->photoIndexes().first();
    m_groupListPanel.pinGroupOfPhoto(photoIndex);
    if (m_groupListPanel.selectGroupOfPhoto(photoIndex))
        m_comparisonView.selectPhoto(photoIndex);
}
