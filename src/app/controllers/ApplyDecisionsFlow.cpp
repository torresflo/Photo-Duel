#include "controllers/ApplyDecisionsFlow.h"

#include "CountText.h"
#include "trash/SystemTrash.h"
#include "widgets/Toast.h"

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
    if (!SystemTrash::isAvailable(m_analysis.folderPath)) {
        QMessageBox::warning(m_parent, SystemTrash::name(),
                             tr("This folder is on a drive without %1 (network or removable drive). "
                                "Photo Duel never deletes files permanently, so nothing was moved.")
                                 .arg(SystemTrash::name()));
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
                    tr("Move %1 (%2) to the %3?")
                        .arg(CountText::format(plan.photoIndexes.size(), tr("rejected photo"), tr("rejected photos")),
                             QLocale().formattedDataSize(plan.totalBytes), SystemTrash::name()),
                    QMessageBox::Cancel, m_parent);
    QPushButton* moveButton = box.addButton(tr("Move to %1").arg(SystemTrash::name()), QMessageBox::AcceptRole);
    box.setDefaultButton(moveButton);

    QString information = tr("The other %1 of the folder are not touched. Moved photos can be restored from the %2.")
                              .arg(CountText::format(plan.untouchedPhotoCount, tr("photo"), tr("photos")), SystemTrash::name());
    if (plan.fullyRejectedGroupCount > 0)
        information += "\n\n" + tr("Warning: every photo is rejected in %1.")
                                     .arg(CountText::format(plan.fullyRejectedGroupCount, tr("group"), tr("groups")));
    box.setInformativeText(information);
    QStringList fileNames;
    for (const qsizetype photoIndex : plan.photoIndexes)
        fileNames.append(m_analysis.photos[photoIndex].fileName());
    box.setDetailedText(fileNames.join("\n"));
    box.exec();
    return box.clickedButton() == moveButton;
}

TrashReport ApplyDecisionsFlow::moveToTrash(const TrashPlan& plan) const
{
    QProgressDialog progress(tr("Moving rejected photos to the %1…").arg(SystemTrash::name()), tr("Stop"), 0,
                             static_cast<int>(plan.photoIndexes.size()), m_parent);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(300);
    const TrashOperation operation(&SystemTrash::moveToTrash);
    return operation.run(m_analysis.photos, plan.photoIndexes, [&progress](qsizetype processed, qsizetype) {
        progress.setValue(static_cast<int>(processed));
        return !progress.wasCanceled();
    });
}

void ApplyDecisionsFlow::showReport(const TrashReport& report) const
{
    QString moved = tr("%1 (%2) moved to the %3")
                        .arg(CountText::format(report.movedPhotoIndexes.size(), tr("photo"), tr("photos")),
                             QLocale().formattedDataSize(report.movedBytes), SystemTrash::name());
    if (report.stopped)
        moved += tr(", stopped before the end");
    if (report.failures.isEmpty()) {
        m_toast.showMessage(moved, 6000);
        return;
    }
    QMessageBox box(QMessageBox::Warning, SystemTrash::name(),
                    tr("%1 could not be moved to the %2.")
                        .arg(CountText::format(report.failures.size(), tr("photo"), tr("photos")), SystemTrash::name()),
                    QMessageBox::Ok, m_parent);
    const QString stayRejected = tr("Photos that could not be moved stay rejected.");
    box.setInformativeText(report.movedPhotoIndexes.isEmpty() ? stayRejected : moved + ". " + stayRejected);
    QStringList lines;
    for (const TrashFailure& failure : report.failures)
        lines.append(QString("%1: %2").arg(m_analysis.photos[failure.photoIndex].fileName(), failure.reason));
    box.setDetailedText(lines.join("\n"));
    box.exec();
}
