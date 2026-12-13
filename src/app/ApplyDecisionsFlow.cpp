#include "ApplyDecisionsFlow.h"

#include "CountText.h"
#include "trash/RecycleBin.h"
#include "widgets/Toast.h"

#include <QFileInfo>
#include <QLocale>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>

ApplyDecisionsFlow::ApplyDecisionsFlow(const FolderAnalysis& analysis, Toast& toast, QWidget* parent)
    : m_analysis(analysis)
    , m_toast(toast)
    , m_parent(parent)
{
}

std::optional<TrashReport> ApplyDecisionsFlow::run(const TrashPlan& plan) const
{
    if (plan.photoIndexes.isEmpty()) {
        m_toast.showMessage(tr("No rejected photos"));
        return std::nullopt;
    }
    if (!RecycleBin::isAvailable(m_analysis.folderPath)) {
        QMessageBox::warning(m_parent, tr("Recycle Bin"),
                             tr("This folder is on a drive without Recycle Bin (network or removable drive). "
                                "Photo Duel never deletes files permanently, so nothing was moved."));
        return std::nullopt;
    }
    if (!confirm(plan))
        return std::nullopt;
    const TrashReport report = moveToTrash(plan);
    showReport(report);
    return report;
}

bool ApplyDecisionsFlow::confirm(const TrashPlan& plan) const
{
    QMessageBox box(QMessageBox::Question, tr("Apply Decisions"),
                    tr("Move %1 (%2) to the Recycle Bin?")
                        .arg(CountText::format(plan.photoIndexes.size(), tr("rejected photo"), tr("rejected photos")),
                             QLocale().formattedDataSize(plan.totalBytes)),
                    QMessageBox::Cancel, m_parent);
    QPushButton* moveButton = box.addButton(tr("Move to Recycle Bin"), QMessageBox::AcceptRole);
    box.setDefaultButton(moveButton);

    QString information = tr("The other %1 of the folder are not touched. Moved photos can be restored from the Recycle Bin.")
                              .arg(CountText::format(plan.untouchedPhotoCount, tr("photo"), tr("photos")));
    if (plan.fullyRejectedGroupCount > 0)
        information += "\n\n" + tr("Warning: every photo is rejected in %1.")
                                     .arg(CountText::format(plan.fullyRejectedGroupCount, tr("group"), tr("groups")));
    box.setInformativeText(information);
    QStringList fileNames;
    for (const qsizetype photoIndex : plan.photoIndexes)
        fileNames.append(fileName(photoIndex));
    box.setDetailedText(fileNames.join("\n"));
    box.exec();
    return box.clickedButton() == moveButton;
}

TrashReport ApplyDecisionsFlow::moveToTrash(const TrashPlan& plan) const
{
    QProgressDialog progress(tr("Moving rejected photos to the Recycle Bin…"), tr("Stop"), 0,
                             static_cast<int>(plan.photoIndexes.size()), m_parent);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(300);
    const TrashOperation operation(&RecycleBin::moveToTrash);
    return operation.run(m_analysis.photos, plan.photoIndexes, [&progress](qsizetype processed, qsizetype) {
        progress.setValue(static_cast<int>(processed));
        return !progress.wasCanceled();
    });
}

void ApplyDecisionsFlow::showReport(const TrashReport& report) const
{
    QString moved = tr("%1 (%2) moved to the Recycle Bin")
                        .arg(CountText::format(report.movedPhotoIndexes.size(), tr("photo"), tr("photos")),
                             QLocale().formattedDataSize(report.movedBytes));
    if (report.stopped)
        moved += tr(", stopped before the end");
    if (report.failures.isEmpty()) {
        m_toast.showMessage(moved, 6000);
        return;
    }
    QMessageBox box(QMessageBox::Warning, tr("Recycle Bin"),
                    tr("%1 could not be moved to the Recycle Bin.")
                        .arg(CountText::format(report.failures.size(), tr("photo"), tr("photos"))),
                    QMessageBox::Ok, m_parent);
    const QString stayRejected = tr("Photos that could not be moved stay rejected.");
    box.setInformativeText(report.movedPhotoIndexes.isEmpty() ? stayRejected : moved + ". " + stayRejected);
    QStringList lines;
    for (const TrashFailure& failure : report.failures)
        lines.append(QString("%1: %2").arg(fileName(failure.photoIndex), failure.reason));
    box.setDetailedText(lines.join("\n"));
    box.exec();
}

QString ApplyDecisionsFlow::fileName(qsizetype photoIndex) const
{
    return QFileInfo(m_analysis.photos[photoIndex].file.path).fileName();
}
