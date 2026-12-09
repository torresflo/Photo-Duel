#pragma once

#include "GroupingParameters.h"
#include "PhotoGrouper.h"
#include "PhotoRecord.h"

struct FolderAnalysis
{
    QString folderPath;
    QList<PhotoRecord> photos;
    QList<PhotoGroup> groups;
};

class FolderAnalyzer
{
public:
    explicit FolderAnalyzer(const GroupingParameters& parameters = {});

    FolderAnalysis analyze(const QString& folderPath) const;

private:
    GroupingParameters m_parameters;

    QList<PhotoRecord> readPhotos(const QString& folderPath) const;
};
