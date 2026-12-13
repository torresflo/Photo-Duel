#pragma once

#include "analysis/FolderAnalyzer.h"
#include "trash/TrashOperation.h"
#include "trash/TrashPlan.h"

#include <QCoreApplication>

#include <optional>

class Toast;
class QWidget;

class ApplyDecisionsFlow
{
    Q_DECLARE_TR_FUNCTIONS(ApplyDecisionsFlow)

public:
    ApplyDecisionsFlow(const FolderAnalysis& analysis, Toast& toast, QWidget* parent);

    std::optional<TrashReport> run(const TrashPlan& plan) const;

private:
    const FolderAnalysis& m_analysis;
    Toast& m_toast;
    QWidget* m_parent = nullptr;

    bool confirm(const TrashPlan& plan) const;
    TrashReport moveToTrash(const TrashPlan& plan) const;
    void showReport(const TrashReport& report) const;
    QString fileName(qsizetype photoIndex) const;
};
