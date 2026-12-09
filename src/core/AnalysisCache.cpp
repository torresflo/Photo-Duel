#include "AnalysisCache.h"

#include <QDir>
#include <QFileInfo>
#include <QSqlQuery>
#include <QTimeZone>
#include <QUuid>
#include <QVariant>

AnalysisCache::AnalysisCache(const QString& folderPath)
    : m_connectionName(QUuid::createUuid().toString())
{
    QSqlDatabase database = QSqlDatabase::addDatabase("QSQLITE", m_connectionName);
    database.setDatabaseName(QDir(folderPath).filePath(fileName));
    m_open = database.open() && prepareSchema();
}

AnalysisCache::~AnalysisCache()
{
    database().close();
    QSqlDatabase::removeDatabase(m_connectionName);
}

bool AnalysisCache::isOpen() const
{
    return m_open;
}

QSqlDatabase AnalysisCache::database() const
{
    return QSqlDatabase::database(m_connectionName, false);
}

bool AnalysisCache::prepareSchema()
{
    QSqlQuery query(database());
    if (!query.exec("PRAGMA user_version") || !query.next())
        return false;
    if (query.value(0).toInt() == schemaVersion)
        return true;

    return query.exec("DROP TABLE IF EXISTS photos")
        && query.exec("CREATE TABLE photos ("
                      "file_name TEXT PRIMARY KEY, file_size INTEGER, modified_ms INTEGER,"
                      "capture_ms INTEGER, capture_offset_seconds INTEGER, latitude REAL, longitude REAL,"
                      "camera_make TEXT, camera_model TEXT, orientation INTEGER, width INTEGER, height INTEGER,"
                      "exposure_time REAL, aperture REAL, iso INTEGER, focal_length REAL,"
                      "thumbnail_offset INTEGER, thumbnail_length INTEGER, perceptual_hash INTEGER)")
        && query.exec(QString("PRAGMA user_version = %1").arg(schemaVersion));
}

QHash<QString, PhotoRecord> AnalysisCache::load(const QString& folderPath) const
{
    QHash<QString, PhotoRecord> records;
    if (!m_open)
        return records;
    QSqlQuery query(database());
    query.setForwardOnly(true);
    if (!query.exec("SELECT * FROM photos"))
        return records;
    while (query.next()) {
        const PhotoRecord record = readRecord(query, folderPath);
        records.insert(QFileInfo(record.file.path).fileName(), record);
    }
    return records;
}

void AnalysisCache::store(const QList<PhotoRecord>& photos)
{
    if (!m_open)
        return;
    QSqlDatabase connection = database();
    connection.transaction();
    QSqlQuery query(connection);
    query.exec("DELETE FROM photos");
    query.prepare("INSERT INTO photos VALUES (:file_name, :file_size, :modified_ms, :capture_ms,"
                  ":capture_offset_seconds, :latitude, :longitude, :camera_make, :camera_model, :orientation,"
                  ":width, :height, :exposure_time, :aperture, :iso, :focal_length, :thumbnail_offset,"
                  ":thumbnail_length, :perceptual_hash)");
    for (const PhotoRecord& photo : photos) {
        bindRecord(query, photo);
        query.exec();
    }
    connection.commit();
}

PhotoRecord AnalysisCache::readRecord(const QSqlQuery& query, const QString& folderPath) const
{
    PhotoRecord record;
    record.file.path = QDir(folderPath).filePath(query.value("file_name").toString());
    record.file.size = query.value("file_size").toLongLong();
    record.file.lastModified = QDateTime::fromMSecsSinceEpoch(query.value("modified_ms").toLongLong());

    PhotoMetadata& metadata = record.metadata;
    if (!query.isNull("capture_ms")) {
        const QVariant offset = query.value("capture_offset_seconds");
        const QTimeZone zone = offset.isNull() ? QTimeZone(QTimeZone::UTC) : QTimeZone::fromSecondsAheadOfUtc(offset.toInt());
        metadata.captureTime = QDateTime::fromMSecsSinceEpoch(query.value("capture_ms").toLongLong(), zone);
    }
    if (!query.isNull("latitude"))
        metadata.position = GeoPosition{query.value("latitude").toDouble(), query.value("longitude").toDouble()};
    metadata.cameraMake = query.value("camera_make").toString();
    metadata.cameraModel = query.value("camera_model").toString();
    metadata.orientation = query.value("orientation").toInt();
    metadata.pixelSize = QSize(query.value("width").toInt(), query.value("height").toInt());
    if (!query.isNull("exposure_time"))
        metadata.exposureTimeSeconds = query.value("exposure_time").toDouble();
    if (!query.isNull("aperture"))
        metadata.apertureFNumber = query.value("aperture").toDouble();
    if (!query.isNull("iso"))
        metadata.isoSensitivity = query.value("iso").toInt();
    if (!query.isNull("focal_length"))
        metadata.focalLengthMillimeters = query.value("focal_length").toDouble();
    if (!query.isNull("thumbnail_offset"))
        metadata.embeddedThumbnail = ByteRange{query.value("thumbnail_offset").toLongLong(),
                                               query.value("thumbnail_length").toLongLong()};
    if (!query.isNull("perceptual_hash"))
        record.perceptualHash = static_cast<quint64>(query.value("perceptual_hash").toLongLong());
    return record;
}

void AnalysisCache::bindRecord(QSqlQuery& query, const PhotoRecord& photo) const
{
    const PhotoMetadata& metadata = photo.metadata;
    const auto optionalValue = [](const auto& value) { return value ? QVariant(*value) : QVariant(); };

    query.bindValue(":file_name", QFileInfo(photo.file.path).fileName());
    query.bindValue(":file_size", photo.file.size);
    query.bindValue(":modified_ms", photo.file.lastModified.toMSecsSinceEpoch());
    query.bindValue(":capture_ms", metadata.captureTime ? QVariant(metadata.captureTime->toMSecsSinceEpoch()) : QVariant());
    const bool hasOffset = metadata.captureTime && metadata.captureTime->timeSpec() == Qt::OffsetFromUTC;
    query.bindValue(":capture_offset_seconds", hasOffset ? QVariant(metadata.captureTime->offsetFromUtc()) : QVariant());
    query.bindValue(":latitude", metadata.position ? QVariant(metadata.position->latitude) : QVariant());
    query.bindValue(":longitude", metadata.position ? QVariant(metadata.position->longitude) : QVariant());
    query.bindValue(":camera_make", metadata.cameraMake);
    query.bindValue(":camera_model", metadata.cameraModel);
    query.bindValue(":orientation", metadata.orientation);
    query.bindValue(":width", metadata.pixelSize.width());
    query.bindValue(":height", metadata.pixelSize.height());
    query.bindValue(":exposure_time", optionalValue(metadata.exposureTimeSeconds));
    query.bindValue(":aperture", optionalValue(metadata.apertureFNumber));
    query.bindValue(":iso", optionalValue(metadata.isoSensitivity));
    query.bindValue(":focal_length", optionalValue(metadata.focalLengthMillimeters));
    query.bindValue(":thumbnail_offset", metadata.embeddedThumbnail ? QVariant(metadata.embeddedThumbnail->offset) : QVariant());
    query.bindValue(":thumbnail_length", metadata.embeddedThumbnail ? QVariant(metadata.embeddedThumbnail->length) : QVariant());
    query.bindValue(":perceptual_hash", photo.perceptualHash ? QVariant(static_cast<qint64>(*photo.perceptualHash)) : QVariant());
}
