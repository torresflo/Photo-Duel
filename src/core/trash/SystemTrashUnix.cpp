#include "trash/SystemTrash.h"

QString SystemTrash::name()
{
    return "Trash";
}

bool SystemTrash::isAvailable(const QString&)
{
    // Qt follows the freedesktop.org trash specification, with a trash folder on each drive, and only
    // renames files into it: a file that cannot be trashed is left in place, never deleted.
    return true;
}

QString SystemTrash::describeFailure(const QString&, const QString& fallback)
{
    return fallback;
}
