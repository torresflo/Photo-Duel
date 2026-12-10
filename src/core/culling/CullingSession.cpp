#include "culling/CullingSession.h"

#include "culling/DecisionStore.h"

#include <QFileInfo>

#include <algorithm>

CullingSession::CullingSession(QObject* parent)
    : QObject(parent)
{
}

CullingSession::~CullingSession() = default;

void CullingSession::open(const QString& folderPath, const QList<PhotoRecord>& photos)
{
    m_store = std::make_unique<DecisionStore>(folderPath);
    const QHash<QString, Decision> stored = m_store->load();
    m_fileNames.clear();
    m_decisions.clear();
    for (const PhotoRecord& photo : photos) {
        const QString fileName = QFileInfo(photo.file.path).fileName();
        m_fileNames.append(fileName);
        m_decisions.append(stored.value(fileName, Decision::Undecided));
    }
}

Decision CullingSession::decision(qsizetype photoIndex) const
{
    return m_decisions.value(photoIndex, Decision::Undecided);
}

void CullingSession::setDecisions(const QHash<qsizetype, Decision>& decisions)
{
    QHash<QString, Decision> decisionsByFileName;
    QList<qsizetype> changedPhotos;
    for (auto entry = decisions.cbegin(); entry != decisions.cend(); ++entry) {
        if (entry.key() < 0 || entry.key() >= m_decisions.size())
            continue;
        m_decisions[entry.key()] = entry.value();
        decisionsByFileName.insert(m_fileNames[entry.key()], entry.value());
        changedPhotos.append(entry.key());
    }
    if (changedPhotos.isEmpty())
        return;
    std::sort(changedPhotos.begin(), changedPhotos.end());
    if (m_store && !m_store->save(decisionsByFileName))
        emit saveFailed();
    emit decisionsChanged(changedPhotos);
}

qsizetype CullingSession::count(Decision decision) const
{
    return m_decisions.count(decision);
}

qsizetype CullingSession::count(const PhotoGroup& group, Decision decision) const
{
    return std::count_if(group.photoIndexes.cbegin(), group.photoIndexes.cend(),
                         [this, decision](qsizetype photoIndex) { return this->decision(photoIndex) == decision; });
}

bool CullingSession::isDone(const PhotoGroup& group) const
{
    return !group.photoIndexes.isEmpty() && count(group, Decision::Undecided) == 0;
}
