#pragma once

#include "FolderScanner.h"
#include "PhotoMetadata.h"

struct PhotoRecord
{
    PhotoFile file;
    PhotoMetadata metadata;

    qint64 timestampMilliseconds() const
    {
        return metadata.captureTime ? metadata.captureTime->toMSecsSinceEpoch()
                                    : file.lastModified.toMSecsSinceEpoch();
    }
};
