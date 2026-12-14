#pragma once

#include "analysis/PhotoRecord.h"
#include "comparison/ChallengerCycle.h"
#include "comparison/ViewMode.h"
#include "faces/FaceParameters.h"

#include <QList>

#include <optional>

class CullingSession;

class ComparisonSelection
{
public:
    ComparisonSelection(const QList<PhotoRecord>& photos, const CullingSession& session);

    void setGroup(const QList<qsizetype>& photoIndexes);
    const QList<qsizetype>& photoIndexes() const;

    qsizetype currentPosition() const;
    qsizetype championPosition() const;
    qsizetype displayedPosition(qsizetype position) const;
    std::optional<qsizetype> currentPhotoIndex() const;
    std::optional<qsizetype> championPhotoIndex() const;
    std::optional<qsizetype> suggestedPhotoIndex() const;
    bool hasChallenger() const;
    qsizetype nextPosition() const;
    qsizetype previousPosition() const;

    ViewMode viewMode() const;
    ViewMode viewModeFor(qsizetype photoCount) const;
    bool canDuel() const;
    const FaceParameters& faceParameters() const;

    void selectPhoto(qsizetype photoIndex);
    void selectNext();
    void selectPrevious();
    void setViewMode(ViewMode mode);
    void lockCurrentPhoto();
    void keepChallengerValid();
    void setBlinking(bool blinking);
    void setFaceParameters(const FaceParameters& parameters);

private:
    static constexpr qsizetype minimumDuelPhotoCount = 3;

    const QList<PhotoRecord>& m_photos;
    const CullingSession& m_session;
    QList<qsizetype> m_photoIndexes;
    qsizetype m_currentPosition = 0;
    qsizetype m_championPosition = 0;
    ViewMode m_chosenMode = ViewMode::Grid;
    bool m_isBlinking = false;
    FaceParameters m_faceParameters;

    void select(qsizetype position);
    void showChallenger(std::optional<qsizetype> position);
    qsizetype blinkPartnerPosition() const;
    qsizetype suggestedPosition() const;
    ChallengerCycle challengerCycle() const;
    qsizetype wrappedPosition(qsizetype position) const;
};
