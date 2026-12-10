#include "loading/PhotoImageCache.h"

#include <QImage>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class PhotoImageCacheTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_directory;
    PhotoRecord m_photo;

    void loadLevel(PhotoImageCache& cache, ImageLevel level) const
    {
        QSignalSpy ready(&cache, &PhotoImageCache::imageReady);
        cache.request(0, level, RequestPriority::Visible);
        QVERIFY(ready.wait(5000));
        QCOMPARE(ready.first().at(1).value<ImageLevel>(), level);
    }

private slots:
    void initTestCase()
    {
        QImage image(2400, 1800, QImage::Format_RGB32);
        image.fill(Qt::darkBlue);
        m_photo.file.path = m_directory.filePath("photo.jpg");
        QVERIFY(image.save(m_photo.file.path, "JPG"));
    }

    void loadsEachLevelAtItsResolution()
    {
        PhotoImageCache cache(512 * 1024 * 1024);
        cache.setPhotos({m_photo});

        loadLevel(cache, ImageLevel::Thumbnail);
        loadLevel(cache, ImageLevel::Screen);
        loadLevel(cache, ImageLevel::Full);

        QCOMPARE(cache.image(0, ImageLevel::Thumbnail).size(), QSize(512, 384));
        QCOMPARE(cache.image(0, ImageLevel::Screen).size(), QSize(2048, 1536));
        QCOMPARE(cache.image(0, ImageLevel::Full).size(), QSize(2400, 1800));
    }

    void fallsBackToBestAvailableLevel()
    {
        PhotoImageCache cache(512 * 1024 * 1024);
        cache.setPhotos({m_photo});
        QVERIFY(cache.bestAvailableImage(0, ImageLevel::Full).isNull());

        loadLevel(cache, ImageLevel::Thumbnail);
        QCOMPARE(cache.bestAvailableImage(0, ImageLevel::Full).size(), QSize(512, 384));

        loadLevel(cache, ImageLevel::Full);
        QCOMPARE(cache.bestAvailableImage(0, ImageLevel::Thumbnail).size(), QSize(512, 384));
        QCOMPARE(cache.bestAvailableImage(0, ImageLevel::Screen).size(), QSize(512, 384));
        QCOMPARE(cache.bestAvailableImage(0, ImageLevel::Full).size(), QSize(2400, 1800));
    }

    void setPhotosClearsImages()
    {
        PhotoImageCache cache(512 * 1024 * 1024);
        cache.setPhotos({m_photo});
        loadLevel(cache, ImageLevel::Thumbnail);

        cache.setPhotos({m_photo});

        QVERIFY(cache.image(0, ImageLevel::Thumbnail).isNull());
    }

    void choosesLevelFromDisplayedSize()
    {
        QCOMPARE(PhotoImageCache::levelForLongSide(300), ImageLevel::Thumbnail);
        QCOMPARE(PhotoImageCache::levelForLongSide(512), ImageLevel::Thumbnail);
        QCOMPARE(PhotoImageCache::levelForLongSide(1500), ImageLevel::Screen);
        QCOMPARE(PhotoImageCache::levelForLongSide(5000), ImageLevel::Full);
    }
};

QTEST_GUILESS_MAIN(PhotoImageCacheTest)
#include "PhotoImageCacheTest.moc"
