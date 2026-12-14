#include "trash/SystemTrash.h"

#include <QDir>
#include <QStorageInfo>

#include <windows.h>

QString SystemTrash::name()
{
    return "Recycle Bin";
}

bool SystemTrash::isAvailable(const QString& folderPath)
{
    // Network and removable drives have no Recycle Bin: Windows would delete the files permanently.
    const QString root = QDir::toNativeSeparators(QStorageInfo(folderPath).rootPath());
    return !root.isEmpty() && GetDriveTypeW(reinterpret_cast<LPCWSTR>(root.utf16())) == DRIVE_FIXED;
}

QString SystemTrash::describeFailure(const QString& filePath, const QString& fallback)
{
    // The shell reports most failures as opaque codes: opening the file exclusively gives a readable reason.
    const QString nativePath = QDir::toNativeSeparators(filePath);
    const HANDLE handle = CreateFileW(reinterpret_cast<LPCWSTR>(nativePath.utf16()), DELETE, 0, nullptr,
                                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        return qt_error_string(static_cast<int>(GetLastError()));
    CloseHandle(handle);
    return fallback;
}
