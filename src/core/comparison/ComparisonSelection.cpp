#include "comparison/ComparisonSelection.h"

#include "comparison/BestPhotoPicker.h"
#include "culling/CullingSession.h"

ComparisonSelection::ComparisonSelection(const QList<PhotoRecord>& photos, const CullingSession& session)
    : m_photos(photos)
    , m_session(session)
{
}

void ComparisonSelection::setGroup(const QList<qsizetype>& photoIndexes)
{
    m_photoIndexes = photoIndexes;
    m_isBlinking = false;
    m_championPosition = suggestedPosition();
    m_currentPosition = 0;
    if (viewMode() == ViewMode::Duel)
        m_currentPosition = challengerCycle().firstFrom(0).value_or(m_championPosition);
}

const QList<qsizetype>& ComparisonSelection::photoIndexes() const
{
    return m_photoIndexes;
}

qsizetype ComparisonSelection::currentPosition() const
{
    return m_currentPosition;
}

qsizetype ComparisonSelection::championPosition() const
{
    return m_championPosition;
}

qsizetype ComparisonSelection::displayedPosition(qsizetype position) const
{
    // Blinking swaps the current photo and its partner on screen; the selection itself is unchanged.
    if (!m_isBlinking)
        return position;
    const qsizetype partner = blinkPartnerPosition();
    if (position == m_currentPosition)
        return partner;
    if (position == partner)
        return m_currentPosition;
    return position;
}

std::optional<qsizetype> ComparisonSelection::currentPhotoIndex() const
{
    if (m_photoIndexes.isEmpty())
        return std::nullopt;
    return m_photoIndexes[m_currentPosition];
}

std::optional<qsizetype> ComparisonSelection::championPhotoIndex() const
{
    if (viewMode() != ViewMode::Duel)
        return std::nullopt;
    return m_photoIndexes[m_championPosition];
}

std::optional<qsizetype> ComparisonSelection::suggestedPhotoIndex() const
{
    return BestPhotoPicker::bestPhoto(m_photos, m_photoIndexes, m_faceParameters);
}

bool ComparisonSelection::hasChallenger() const
{
    return m_currentPosition != m_championPosition;
}

qsizetype ComparisonSelection::nextPosition() const
{
    if (viewMode() == ViewMode::Duel)
        return challengerCycle().next(m_currentPosition).value_or(m_championPosition);
    return wrappedPosition(m_currentPosition + 1);
}

qsizetype ComparisonSelection::previousPosition() const
{
    if (viewMode() == ViewMode::Duel)
        return challengerCycle().previous(m_currentPosition).value_or(m_championPosition);
    return wrappedPosition(m_currentPosition - 1);
}

ViewMode ComparisonSelection::viewMode() const
{
    return viewModeFor(m_photoIndexes.size());
}

ViewMode ComparisonSelection::viewModeFor(qsizetype photoCount) const
{
    // Duel mode stays chosen across groups, but a group too small for it is shown as a grid.
    if (m_chosenMode == ViewMode::Duel && photoCount < minimumDuelPhotoCount)
        return ViewMode::Grid;
    return m_chosenMode;
}

bool ComparisonSelection::canDuel() const
{
    return m_photoIndexes.size() >= minimumDuelPhotoCount;
}

void ComparisonSelection::selectPhoto(qsizetype photoIndex)
{
    const qsizetype position = m_photoIndexes.indexOf(photoIndex);
    if (position < 0)
        return;
    if (viewMode() != ViewMode::Duel)
        select(position);
    else if (position != m_championPosition)
        showChallenger(challengerCycle().firstFrom(position));
}

void ComparisonSelection::selectNext()
{
    select(nextPosition());
}

void ComparisonSelection::selectPrevious()
{
    select(previousPosition());
}

void ComparisonSelection::setViewMode(ViewMode mode)
{
    if (mode == m_chosenMode)
        return;
    if (mode == ViewMode::Duel) {
        if (!canDuel())
            return;
        m_championPosition = suggestedPosition();
    }
    m_chosenMode = mode;
    keepChallengerValid();
}

void ComparisonSelection::lockCurrentPhoto()
{
    if (!canDuel())
        return;
    const qsizetype challenger = viewMode() == ViewMode::Duel ? m_championPosition : m_currentPosition;
    m_championPosition = m_currentPosition;
    m_chosenMode = ViewMode::Duel;
    showChallenger(challengerCycle().firstFrom(challenger));
}

void ComparisonSelection::keepChallengerValid()
{
    if (viewMode() == ViewMode::Duel)
        showChallenger(challengerCycle().firstFrom(m_currentPosition));
}

const FaceParameters& ComparisonSelection::faceParameters() const
{
    return m_faceParameters;
}

void ComparisonSelection::setFaceParameters(const FaceParameters& parameters)
{
    m_faceParameters = parameters;
}

void ComparisonSelection::setBlinking(bool blinking)
{
    m_isBlinking = blinking;
}

void ComparisonSelection::select(qsizetype position)
{
    if (!m_photoIndexes.isEmpty())
        m_currentPosition = position;
}

void ComparisonSelection::showChallenger(std::optional<qsizetype> position)
{
    // Without any challenger left, the champion becomes the current photo, so keys decide it.
    select(position.value_or(m_championPosition));
}

qsizetype ComparisonSelection::blinkPartnerPosition() const
{
    return viewMode() == ViewMode::Duel ? m_championPosition : nextPosition();
}

qsizetype ComparisonSelection::suggestedPosition() const
{
    const std::optional<qsizetype> best = suggestedPhotoIndex();
    return best ? m_photoIndexes.indexOf(*best) : 0;
}

ChallengerCycle ComparisonSelection::challengerCycle() const
{
    QList<Decision> decisions;
    for (const qsizetype photoIndex : m_photoIndexes)
        decisions.append(m_session.decision(photoIndex));
    return ChallengerCycle(decisions, m_championPosition);
}

qsizetype ComparisonSelection::wrappedPosition(qsizetype position) const
{
    const qsizetype count = m_photoIndexes.size();
    return count == 0 ? 0 : (position % count + count) % count;
}
