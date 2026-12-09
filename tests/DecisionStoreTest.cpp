#include "AnalysisCache.h"
#include "DecisionStore.h"

#include <QDir>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

class DecisionStoreTest : public QObject
{
    Q_OBJECT

private:
    PhotoRecord record(const QString& folderPath, const QString& fileName) const
    {
        PhotoRecord photo;
        photo.file.path = QDir(folderPath).filePath(fileName);
        photo.file.size = 10;
        photo.file.lastModified = QDateTime::fromMSecsSinceEpoch(1790000000000);
        return photo;
    }

private slots:
    void emptyStoreLoadsNothing()
    {
        QTemporaryDir directory;
        DecisionStore store(directory.path());
        QVERIFY(store.isOpen());
        QVERIFY(store.load().isEmpty());
    }

    void roundTripsDecisions()
    {
        QTemporaryDir directory;
        QVERIFY(DecisionStore(directory.path()).save({{"a.jpg", Decision::Keep}, {"b.jpg", Decision::Reject}}));

        const QHash<QString, Decision> loaded = DecisionStore(directory.path()).load();
        QCOMPARE(loaded.size(), 2);
        QCOMPARE(loaded.value("a.jpg"), Decision::Keep);
        QCOMPARE(loaded.value("b.jpg"), Decision::Reject);
    }

    void savingUpdatesAndUndecidedRemoves()
    {
        QTemporaryDir directory;
        DecisionStore store(directory.path());
        store.save({{"a.jpg", Decision::Keep}, {"b.jpg", Decision::Reject}});
        store.save({{"a.jpg", Decision::Reject}, {"b.jpg", Decision::Undecided}});

        const QHash<QString, Decision> loaded = store.load();
        QCOMPARE(loaded.keys(), QStringList({"a.jpg"}));
        QCOMPARE(loaded.value("a.jpg"), Decision::Reject);
    }

    void decisionsSurviveAnalysisCacheReset()
    {
        QTemporaryDir directory;
        DecisionStore(directory.path()).save({{"a.jpg", Decision::Keep}});
        {
            QSqlDatabase database = QSqlDatabase::addDatabase("QSQLITE", "outdated");
            database.setDatabaseName(directory.filePath(FolderDatabase::fileName));
            QVERIFY(database.open());
            QVERIFY(QSqlQuery(database).exec("PRAGMA user_version = 0"));
            database.close();
        }
        QSqlDatabase::removeDatabase("outdated");

        AnalysisCache cache(directory.path());
        cache.store({record(directory.path(), "a.jpg")});

        QCOMPARE(DecisionStore(directory.path()).load().value("a.jpg"), Decision::Keep);
    }
};

QTEST_GUILESS_MAIN(DecisionStoreTest)
#include "DecisionStoreTest.moc"
