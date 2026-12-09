#pragma once

#include "FolderScanner.h"
#include "PhotoMetadata.h"

#include <optional>

struct PhotoRecord
{
    PhotoFile file;
    PhotoMetadata metadata;
    std::optional<quint64> perceptualHash;

    qint64 timestampMilliseconds() const
    {
        return metadata.captureTime ? metadata.captureTime->toMSecsSinceEpoch()
                                    : file.lastModified.toMSecsSinceEpoch();
    }
};
