#pragma once

#include <QWidget>

class QAction;
class QHBoxLayout;
class QLabel;
class QProgressBar;
class QPushButton;

class HeaderBar : public QWidget
{
    Q_OBJECT

public:
    HeaderBar(QAction& applyAction, QWidget& viewModeControl, QWidget* parent = nullptr);

    void setFolder(const QString& folderPath);
    void setStatus(const QString& text);
    void showAnalysisProgress(qsizetype processedPhotos, qsizetype totalPhotos);
    void hideAnalysisProgress();
    void setGroupProgress(qsizetype doneGroups, qsizetype totalGroups);
    void setDecisionCounts(qsizetype keptPhotos, qsizetype rejectedPhotos);

private:
    static constexpr int groupProgressWidth = 180;

    QLabel* m_folderLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_groupProgressLabel = nullptr;
    QProgressBar* m_groupProgressBar = nullptr;
    QLabel* m_keptLabel = nullptr;
    QLabel* m_rejectedLabel = nullptr;
    QPushButton* m_applyButton = nullptr;
    QProgressBar* m_analysisProgressBar = nullptr;

    QWidget* createFolderColumn();
    QHBoxLayout* createNavigationSection(QWidget& viewModeControl);
    QWidget* createGroupProgressColumn();
    QWidget* createDecisionCounts();
    QPushButton* createApplyButton(QAction& applyAction);
    static QProgressBar* createThinProgressBar(int height);
};
